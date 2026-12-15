"""ROM-only local preparation, no C compiler and no network."""
import hashlib,json,zipfile,zlib
from pathlib import Path
from audit import EXPECTED,main_image
from portable_v078 import atomic_bytes
ASSETS=('main_image.bin','eeprom.bin','z80_rom.bin','samples.bin','terrain.bin','sprites.bin','text.bin')
ROM_NAME='rungun.zip'

def sha(data): return hashlib.sha256(data).hexdigest()
def read_rom(path,expected):
    if not path.is_file(): raise FileNotFoundError(path)
    with zipfile.ZipFile(path) as z:
        files={}
        for name,info in expected.items():
            entries=[e for e in z.infolist() if e.filename==name]
            if len(entries)!=1: raise ValueError(f'{name}: missing or duplicate / absent ou duplique')
            e=entries[0]
            if e.file_size!=info['bytes'] or f'{e.CRC:08x}'!=info['crc32']: raise ValueError(f'{name}: wrong ROM revision / version de ROM incorrecte')
            b=z.read(e)
            if sha(b)!=info['sha256']: raise ValueError(f'{name}: SHA-256 mismatch / fichier incorrect')
            files[name]=b
    return files

def make_assets(r):
    sprites=bytearray(0x800000)
    for i,n in enumerate(('247-a11','247-a08','247-a09','247-a10')):
        sprites[2*i::8]=r[n][::2];sprites[2*i+1::8]=r[n][1::2]
    return dict(zip(ASSETS,(bytes(main_image(r)),r['rungun.nv'],r['247a05'],r['247-a06']+r['247-a07'],r['247a13'],bytes(sprites),r['247-a12'])))

def rom_manifest(r):
    if set(r)!=set(EXPECTED[ROM_NAME]): raise ValueError('Wrong ROM inventory')
    return {n:{'bytes':len(b),'crc32':EXPECTED[ROM_NAME][n],'sha256':sha(b)} for n,b in r.items()}

def prepare(path,folder,manifest):
    r=read_rom(path,manifest['rom_files'])
    assets=make_assets(r)
    if set(manifest['asset_hashes'])!=set(ASSETS) or any(sha(b)!=manifest['asset_hashes'][n] for n,b in assets.items()):
        raise ValueError('ROM does not match the precompiled engine / ROM incompatible avec le moteur compile')
    folder.mkdir(parents=True,exist_ok=True)
    for n,b in assets.items():
        target=folder/n
        if not target.is_file() or sha(target.read_bytes())!=manifest['asset_hashes'][n]: atomic_bytes(target,b)
