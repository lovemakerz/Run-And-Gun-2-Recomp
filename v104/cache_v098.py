"""Reuse verified shader downloads from nearby previous releases, without modifying them."""
from pathlib import Path
import catalogue_v087 as cat
import slang_v073 as slang
import sdl_bundle_v098 as sdl

def candidates(root, romdir):
    root, romdir = Path(root).resolve(), Path(romdir).resolve()
    found = [romdir.parent, romdir.parent/'_moteur']
    for parent in (root.parent.parent, romdir.parent.parent):
        try:
            dirs = sorted((p for p in parent.iterdir() if p.is_dir() and p.name.lower().startswith('runandgun')), key=lambda p:p.stat().st_mtime, reverse=True)
        except OSError:
            continue
        for d in dirs:
            found.extend((d,d/'_moteur'))
            try:
                for child in d.iterdir():
                    if child.is_dir() and child.name.lower().startswith('runandgun'):
                        found.extend((child,child/'_moteur'))
            except OSError:
                pass
    return list(dict.fromkeys(p.resolve() for p in found if p.is_dir() and p.resolve()!=root))

def reuse(root, romdir, python_sha):
    root=Path(root); dest=root/'shaders_v084'
    for previous in candidates(root,romdir):
        old=previous/'shaders_v084'
        try:
            if not cat.runtime_valid(dest) and cat.runtime_valid(old):
                meta=cat.read_json(old/'runtime'/'manifest.json')
                for name in meta['files']:
                    cat.atomic_bytes(dest/'runtime'/name,(old/'runtime'/name).read_bytes())
                cat.atomic_bytes(dest/'runtime'/'manifest.json',(old/'runtime'/'manifest.json').read_bytes())
                print('Cache librashader retrouve.',flush=True)
            if not (dest/'revision.json').exists():
                rev=cat.read_json(old/'revision.json').get('commit','')
                if isinstance(rev,str) and cat.HEX.fullmatch(rev):cat.json_write(dest/'revision.json',{'commit':rev,'repository':'libretro/slang-shaders'})
            for mode in cat.PRESETS:
                if cat.preset_valid(dest,mode) or not cat.preset_valid(old,mode):continue
                meta=cat.read_json(old/'installed'/f'{mode}.json');commit=meta['commit']
                for name,sha in meta['files'].items():
                    target=cat.local(dest/'upstream'/commit,name)
                    if not cat.file_valid(target,sha):cat.atomic_bytes(target,cat.local(old/'upstream'/commit,name).read_bytes())
                cat.json_write(dest/'installed'/f'{mode}.json',meta)
                print('Shader retrouve : '+cat.PRESETS[mode][0],flush=True)
        except (OSError,ValueError,TypeError,KeyError) as e:
            print('Ancien cache ignore : '+str(e),flush=True)
        for tag,name in slang.SOURCES.items():
            target=root/'shader_sources_v073'/name
            try:
                if target.is_file():slang.adapt(target.read_text(encoding='utf-8-sig'),tag);continue
            except (OSError,ValueError,UnicodeError):pass
            for folder in ('shader_sources_v073','shader_sources_v072'):
                source=previous/folder/name
                try:
                    data=source.read_bytes();slang.adapt(data.decode('utf-8-sig'),tag)
                    cat.atomic_bytes(target,data);break
                except (OSError,ValueError,UnicodeError):pass
        target=root/'publication_cache_v090'/'python-embed.zip';source=previous/'publication_cache_v090'/'python-embed.zip'
        try:
            if not cat.file_valid(target,python_sha) and cat.file_valid(source,python_sha):cat.atomic_bytes(target,source.read_bytes())
        except OSError:pass

        name=f'SDL2-{sdl.VERSION}-win32-x64.zip'
        target=root/'publication_cache_v090'/name;source=previous/'publication_cache_v090'/name
        try:
            if not cat.file_valid(target,sdl.SHA) and cat.file_valid(source,sdl.SHA):
                cat.atomic_bytes(target,source.read_bytes())
                print('Cache SDL2 retrouve et verifie.',flush=True)
        except OSError:pass
