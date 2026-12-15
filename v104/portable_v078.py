"""Local user data. No writes to AppData. Old preferences imported once, read-only."""
import contextlib, json, os, shutil, tempfile
from pathlib import Path

def atomic_bytes(path, data):
    path.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent,delete=False) as f:
        tmp=Path(f.name)
        try:
            f.write(data);f.flush();os.fsync(f.fileno())
        except BaseException:
            f.close();tmp.unlink(missing_ok=True);raise
    try:os.replace(tmp,path)
    finally:tmp.unlink(missing_ok=True)

@contextlib.contextmanager
def exclusive(folder):
    folder.mkdir(parents=True,exist_ok=True)
    with (folder/'.session.lock').open('a+b') as f:
        if f.tell()==0:f.write(b'0');f.flush()
        f.seek(0)
        if os.name=='nt':
            import msvcrt
            try:msvcrt.locking(f.fileno(),msvcrt.LK_NBLCK,1)
            except OSError as e:raise RuntimeError('Une autre session du jeu utilise deja les sauvegardes locales.') from e
            try:yield
            finally:f.seek(0);msvcrt.locking(f.fileno(),msvcrt.LK_UNLCK,1)
        else:
            import fcntl
            try:fcntl.flock(f,fcntl.LOCK_EX|fcntl.LOCK_NB)
            except OSError as e:raise RuntimeError('Une autre session du jeu utilise deja les sauvegardes locales.') from e
            try:yield
            finally:fcntl.flock(f,fcntl.LOCK_UN)

def migrate(folder, read_menu, read_fullscreen, legacy=None):
    marker=folder/'.migration_v078'
    if marker.exists():return
    # User settings from V071..V077 were outside the game. Copy, never delete.
    if legacy is None:
        value=os.environ.get('LOCALAPPDATA')
        legacy=Path(value)/'RunAndGunRecomp' if value else None
    if legacy is not None:
        if not (folder/'menu.json').exists():
            for ver in range(77,70,-1):
                source=legacy/f'menu_v{ver:03d}.json'
                if source.is_file():
                    atomic_bytes(folder/'menu.json',json.dumps(read_menu(source),indent=2).encode());break
        if not (folder/'display.json').exists() and (legacy/'display.json').is_file():
            atomic_bytes(folder/'display.json',json.dumps({'fullscreen':read_fullscreen(legacy/'display.json')}).encode())
    atomic_bytes(marker,b'local only\n')

def prepare_eeprom(folder, factory):
    path=folder/'rungun.nv';original=factory.read_bytes()
    if len(original)!=128:raise RuntimeError('EEPROM usine invalide.')
    if not path.exists():atomic_bytes(path,original)
    data=path.read_bytes()
    if len(data)!=128:raise RuntimeError('Sauvegarde BIOS locale invalide. Conserve le fichier et restaure une copie .bak.')
    # Previous session recovery: only replace the backup with a complete 128-byte file.
    backup=folder/'rungun.nv.bak'
    if not backup.exists() or backup.read_bytes()!=data:atomic_bytes(backup,data)
    return path

def reset_eeprom(folder):
    # Explicit reset only. Retain the old image under a unique name, even if corrupt.
    import time
    with exclusive(folder):
        path=folder/'rungun.nv'
        if path.exists():
            backup=folder/f'rungun.reset-{time.time_ns()}.bak'
            path.rename(backup)
            return backup
