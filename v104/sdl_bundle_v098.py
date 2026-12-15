"""Download and verify the official, pinned SDL2 x64 runtime during creator publication."""
import hashlib,io,zipfile
from pathlib import Path
from catalogue_v087 import fetch,atomic_bytes
VERSION='2.32.10'
# Exact upstream LICENSE.txt from release-2.32.10, git blob 23abb73f2b67d1f5b5b9b4d6c949654d525173bb.
LICENSE_FILE=Path(__file__).with_name('SDL2_LICENSE_2.32.10.txt')
LICENSE_SHA='97f35b302b361680ec1e891e95d2d52097bb95abff361434916d99dc1305f127'
SHA='6cf9706eefd0a4a06dc764007934d428afaf029fabdd408a9e646048c91e18fb'
URL=f'https://github.com/libsdl-org/SDL/releases/download/release-{VERSION}/SDL2-{VERSION}-win32-x64.zip'
def extract(raw,engine):
    if hashlib.sha256(raw).hexdigest()!=SHA:raise ValueError('SDL2 official SHA-256 mismatch')
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        dlls=[i for i in z.infolist() if not i.is_dir() and Path(i.filename).name=='SDL2.dll']
        if len(dlls)!=1 or dlls[0].file_size>8*1024*1024:raise ValueError('Invalid SDL2 DLL bundle')
        data=z.read(dlls[0]);
        if len(data)<64 or data[:2]!=b'MZ':raise ValueError('Invalid SDL2 PE binary')
        pos=int.from_bytes(data[60:64],'little')
        if data[pos:pos+6]!=b'PE\x00\x00\x64\x86':raise ValueError('SDL2 x64 required')
        # The binary-only release need not contain a file named LICENSE.
        # Always include the exact license from the matching upstream source tag.
        license_data=LICENSE_FILE.read_bytes()
        if hashlib.sha256(license_data).hexdigest()!=LICENSE_SHA:
            raise ValueError('SDL2 bundled upstream license SHA-256 mismatch')
        notices=[]
        for i in z.infolist():
            name=Path(i.filename).name
            if not i.is_dir() and any(x in name.lower() for x in ('license','copying','notice','readme-sdl')) and i.file_size<256*1024:
                notice=z.read(i)
                if notice.strip() and notice.strip()!=license_data.strip():
                    notices.append(name.encode('utf-8')+b'\n'+notice)
        engine.mkdir(parents=True,exist_ok=True)
        atomic_bytes(engine/'SDL2_LICENSE.txt',license_data)
        if notices:atomic_bytes(engine/'SDL2_NOTICES.txt',b'\n\n'.join(notices))
        atomic_bytes(engine/'SDL2.dll',data)
        print('SDL2 x64 : SHA-256 verifie, licence officielle 2.32.10 incluse.',flush=True)

def install(cache,engine):
    p=cache/f'SDL2-{VERSION}-win32-x64.zip'
    try:raw=p.read_bytes()
    except OSError:raw=b''
    if hashlib.sha256(raw).hexdigest()!=SHA:
        raw=fetch(URL,4*1024*1024)
        if hashlib.sha256(raw).hexdigest()!=SHA:raise ValueError('SDL2 official SHA-256 mismatch')
        atomic_bytes(p,raw)
    extract(raw,engine)
