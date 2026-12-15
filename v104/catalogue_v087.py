"""Portable, opt-in curated upstream Slang downloads. No ROM access."""
import argparse, hashlib, json, os, posixpath, re, shutil, tempfile, urllib.request, urllib.parse, zipfile
from pathlib import Path, PurePosixPath
from portable_v078 import atomic_bytes, exclusive
ROOT=Path(__file__).resolve().parent
CACHE=ROOT/'shaders_v084'
PRESETS={12:('CRT Geom Deluxe','crt/crt-geom-deluxe.slangp'),13:('CRT Guest Advanced','crt/crt-guest-advanced.slangp'),14:('CRT Guest Advanced HD','crt/crt-guest-advanced-hd.slangp'),15:('CRT Guest Advanced NTSC','crt/crt-guest-advanced-ntsc.slangp'),16:('CRT Royale','crt/crt-royale.slangp')}
LIBRA_VERSION='0.11.2'
LIBRA_URL='https://github.com/SnowflakePowered/librashader/releases/download/librashader-v0.11.2/librashader-x86_64-windows-0.11.2-optimized.zip'
LIBRA_SHA='7d918f2fe2aa9e4534ad84ec7f094f2a27b5f2fdddb68ad389f129fbfab50380'
HEADER_URL='https://raw.githubusercontent.com/SnowflakePowered/librashader/librashader-v0.11.2/include/librashader.h'
REV_URL='https://api.github.com/repos/libretro/slang-shaders/commits/master'
HEX=re.compile(r'^[0-9a-f]{40}$')
MAX_FILE=32*1024*1024

def digest(data):return hashlib.sha256(data).hexdigest()
def json_write(path,data):atomic_bytes(path,(json.dumps(data,indent=2,ensure_ascii=False)+'\n').encode())
def fetch(url,limit):
    req=urllib.request.Request(url,headers={'User-Agent':'RunAndGunRecomp/0.0.87','Accept':'application/vnd.github+json' if url==REV_URL else '*/*'})
    with urllib.request.urlopen(req,timeout=40) as f:
        if urllib.parse.urlparse(f.geturl()).scheme!='https':raise ValueError('HTTPS required')
        data=f.read(limit+1)
    if len(data)>limit:raise ValueError('Download exceeds limit')
    return data

def read_json(path):
    try:
        v=json.loads(path.read_text(encoding='utf-8'));return v if isinstance(v,dict) else {}
    except (OSError,ValueError,TypeError):return {}

def safe_rel(parent,ref):
    ref=ref.strip().replace('\\','/')
    if not ref or ref.startswith('/') or ':' in ref or '\x00' in ref:raise ValueError('Invalid shader path: '+ref)
    parts=PurePosixPath(posixpath.normpath(posixpath.join(posixpath.dirname(parent),ref))).parts
    if not parts or any(x in ('.','..') or not re.fullmatch(r'[A-Za-z0-9_. +@()\-]+',x) or x.endswith(('.', ' ')) or x.split('.')[0].upper() in {'CON','PRN','AUX','NUL',*[f'COM{i}' for i in range(1,10)],*[f'LPT{i}' for i in range(1,10)]} for x in parts):raise ValueError('Unsafe shader path: '+ref)
    return '/'.join(parts)

def local(root,rel):
    p=root.joinpath(*PurePosixPath(rel).parts)
    if not p.resolve().is_relative_to(root.resolve()):raise ValueError('Path leaves shader folder')
    return p

def dependencies(rel,data):
    ext=PurePosixPath(rel).suffix.lower()
    if ext not in ('.slangp','.slang','.h','.inc','.glsl'):return []
    text=data.decode('utf-8-sig');text=re.sub(r'/\*.*?\*/','',text,flags=re.S)
    refs=[]
    if ext=='.slangp':
        refs.extend(re.findall(r'^\s*#reference\s+["<]([^">]+)[">]',text,re.M))
        values={}
        for k,v in re.findall(r'^\s*([\w]+)\s*=\s*(.*?)\s*$',text,re.M):
            v=v.split('#',1)[0].strip().strip('"');values[k]=v
        for k,v in values.items():
            if re.fullmatch(r'shader\d+',k):refs.append(v)
        for name in values.get('textures','').split(';'):
            if name.strip():
                if name.strip() not in values:raise ValueError('Missing LUT '+name)
                refs.append(values[name.strip()])
    else:
        refs.extend(re.findall(r'^\s*#\s*include\s+["<]([^">]+)[">]',text,re.M))
    return list(dict.fromkeys(safe_rel(rel,x) for x in refs))

def revision(cache,downloader=fetch):
    p=cache/'revision.json';old=read_json(p).get('commit','')
    if isinstance(old,str) and HEX.fullmatch(old):return old
    commit=json.loads(downloader(REV_URL,1024*1024))['sha']
    if not isinstance(commit,str) or not HEX.fullmatch(commit):raise ValueError('Invalid upstream revision')
    json_write(p,{'commit':commit,'repository':'libretro/slang-shaders'});return commit

def file_valid(path,sha):
    try:return path.is_file() and isinstance(sha,str) and digest(path.read_bytes())==sha
    except OSError:return False

def runtime_valid(cache):
    root=cache/'runtime';info=read_json(root/'manifest.json');files=info.get('files',{})
    if info.get('version')!=LIBRA_VERSION or info.get('archive_sha256')!=LIBRA_SHA or not isinstance(files,dict) or not {'librashader.dll','librashader.h'}.issubset(files):return False
    try:return all(name==safe_rel('',name) and '/' not in name and file_valid(local(root,name),sha) for name,sha in files.items())
    except (ValueError,TypeError):return False

def install_runtime(cache,downloader=fetch):
    if runtime_valid(cache):return
    print('librashader '+LIBRA_VERSION+' (Windows x64) ...',flush=True)
    raw=downloader(LIBRA_URL,96*1024*1024)
    if digest(raw)!=LIBRA_SHA:raise ValueError('librashader archive SHA-256 mismatch')
    import io
    entries={}
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        for f in z.infolist():
            name=PurePosixPath(f.filename.replace('\\','/')).name
            if f.is_dir() or not (name.lower().endswith('.dll') or name.lower()=='librashader.h' or name.lower().startswith(('license','copying','notice'))):continue
            if f.file_size>128*1024*1024 or name!=safe_rel('',name):raise ValueError('Invalid runtime archive entry')
            data=z.read(f)
            if name in entries and entries[name]!=data:raise ValueError('Ambiguous runtime archive entry '+name)
            entries[name]=data
    if 'librashader.dll' not in entries:raise ValueError('Official DLL missing from archive')
    if 'librashader.h' not in entries:entries['librashader.h']=downloader(HEADER_URL,1024*1024)
    if b'libra_vk_filter_chain_create' not in entries['librashader.h']:raise ValueError('Invalid C API header')
    root=cache/'runtime';root.mkdir(parents=True,exist_ok=True)
    for name,data in entries.items():atomic_bytes(root/name,data)
    json_write(root/'manifest.json',{'version':LIBRA_VERSION,'archive_sha256':LIBRA_SHA,'files':{name:digest(data) for name,data in entries.items()}})
    if not runtime_valid(cache):raise ValueError('Runtime verification failed')

def preset_valid(cache,mode):
    if mode not in PRESETS:return False
    info=read_json(cache/'installed'/f'{mode}.json');commit=info.get('commit','');files=info.get('files',{})
    if not isinstance(commit,str) or not HEX.fullmatch(commit) or not isinstance(files,dict) or info.get('preset')!=PRESETS[mode][1] or PRESETS[mode][1] not in files:return False
    root=cache/'upstream'/commit
    try:return all(name==safe_rel('',name) and file_valid(local(root,name),sha) for name,sha in files.items())
    except (ValueError,TypeError):return False

def install_preset(cache,mode,downloader=fetch):
    if mode not in PRESETS:raise ValueError('Unknown preset')
    if preset_valid(cache,mode):return
    commit=revision(cache,downloader);root=cache/'upstream'/commit
    name,preset=PRESETS[mode];print(name+' ...',flush=True)
    done={};pending=[preset];total=0
    while pending:
        rel=pending.pop()
        if rel in done:continue
        if len(done)>=512:raise ValueError('Too many dependencies')
        path=local(root,rel)
        # Re-fetch files on installation, rather than trusting an unverified partial download.
        url='https://raw.githubusercontent.com/libretro/slang-shaders/'+commit+'/'+urllib.parse.quote(rel,safe='/')
        data=downloader(url,MAX_FILE);total+=len(data)
        if total>192*1024*1024:raise ValueError('Preset exceeds size limit')
        pending.extend(dependencies(rel,data));atomic_bytes(path,data);done[rel]=digest(data)
        print('  '+rel,flush=True)
    json_write(cache/'installed'/f'{mode}.json',{'preset':preset,'commit':commit,'files':done})
    if not preset_valid(cache,mode):raise ValueError('Preset verification failed')

def installed(cache=CACHE):
    if not runtime_valid(cache):return {}
    result={}
    for mode,(name,rel) in PRESETS.items():
        if preset_valid(cache,mode):
            info=read_json(cache/'installed'/f'{mode}.json');result[mode]=local(cache/'upstream'/info['commit'],rel).resolve()
    return result

def recovery_path(saves):return saves/'multipass_recovery.json'
def quarantine(saves,mode):
    if mode not in PRESETS:return
    existing=read_json(recovery_path(saves)).get('disabled',[])
    modes={x for x in existing if type(x) is int and x in PRESETS} if isinstance(existing,list) else set()
    json_write(recovery_path(saves),{'disabled':sorted(modes|{mode})})
def clear_quarantine(saves,modes):
    existing=read_json(recovery_path(saves)).get('disabled',[])
    remaining=sorted({x for x in existing if type(x) is int and x in PRESETS}-set(modes)) if isinstance(existing,list) else []
    if remaining:json_write(recovery_path(saves),{'disabled':remaining})
    else:recovery_path(saves).unlink(missing_ok=True)
def runtime_environment(cache=CACHE,saves=None):
    presets=installed(cache)
    if saves is not None:
        disabled=read_json(recovery_path(saves)).get('disabled',[])
        if isinstance(disabled,list):presets={mode:path for mode,path in presets.items() if mode not in disabled}
    if not presets:return {}
    return {'RUNGUN_MP_DLL':str((cache/'runtime'/'librashader.dll').resolve()),'RUNGUN_MP_MASK':str(sum(1<<mode for mode in presets)),**{f'RUNGUN_MP_{mode}':str(path) for mode,path in presets.items()}}

def parse_selection(values):
    """Accept a single CSV argument, discrete IDs, or legacy PowerShell grouped IDs."""
    ids=[]
    for value in values or []:
        value=value.strip()
        if not re.fullmatch(r'[0-9]+(?:[ ,\t]+[0-9]+)*',value):
            raise ValueError('Invalid preset list: '+repr(value))
        for token in re.split(r'[ ,\t]+',value):
            # Bound input before integer conversion; only curated IDs are accepted.
            if len(token)>2 or int(token) not in PRESETS:
                raise ValueError('Unknown preset: '+token)
            ids.append(int(token))
    if not ids:raise ValueError('Select at least one preset')
    return list(dict.fromkeys(ids))

def main(argv=None):
    p=argparse.ArgumentParser();g=p.add_mutually_exclusive_group(required=True);g.add_argument('--install',nargs='+');g.add_argument('--status',action='store_true');a=p.parse_args(argv)
    if a.status:
        have=installed();disabled=read_json(recovery_path(ROOT/'saves')).get('disabled',[]);disabled=disabled if isinstance(disabled,list) else [];print(json.dumps([{'id':k,'name':v[0],'installed':k in have,'disabled':k in disabled} for k,v in PRESETS.items()]));return 0
    try: selected=parse_selection(a.install)
    except ValueError as e:p.error(str(e))
    print('Selected preset IDs: '+','.join(map(str,selected)),flush=True)
    with exclusive(ROOT/'saves'), exclusive(CACHE):
        try:install_runtime(CACHE)
        except Exception as e:
            print('ERROR librashader: '+str(e),flush=True);return 1
        failed=[]
        for mode in selected:
            try:install_preset(CACHE,mode);clear_quarantine(ROOT/'saves',[mode])
            except Exception as e:failed.append(mode);print('ERROR '+PRESETS[mode][0]+': '+str(e),flush=True)
        print('Ready: '+', '.join(PRESETS[k][0] for k in installed()),flush=True)
        return int(bool(failed))
if __name__=='__main__':raise SystemExit(main())
