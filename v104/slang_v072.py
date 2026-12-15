"""Import specific official single-pass Libretro shaders into the Vulkan compute host.
Not a general Slang preset parser. Originals remain unmodified in the local cache.
"""
import re,urllib.request,os,time
from pathlib import Path
BASE='https://raw.githubusercontent.com/libretro/slang-shaders/master/crt/shaders/'
SOURCES={'easy':'crt-easymode.slang','lottes':'crt-lottes.slang'}

def adapt(src,tag):
    if tag not in SOURCES: raise ValueError('Unknown shader')
    if src.count('#pragma stage fragment')!=1: raise ValueError('Unsupported fragment layout')
    defaults=re.findall(r'^\s*#pragma parameter\s+(\w+)\s+"[^"]*"\s+([-+0-9.eE]+)\s+',src,re.M)
    block=re.search(r'layout\s*\(push_constant\)\s*uniform\s+\w+\s*\{([^}]+)\}\s*params\s*;',src,re.S)
    if not block: raise ValueError('Unsupported push constants')
    names=re.findall(r'\bfloat\s+(\w+)\s*;',block[1]); values=dict(defaults)
    if not names or set(names)!=set(values):raise ValueError('Unexpected parameter list')
    body=src.split('#pragma stage fragment',1)[1]
    body,n=re.subn(r'^\s*layout[^\n]*\b(?:vTexCoord|FragColor|Source)\s*;\s*$', '',body,flags=re.M)
    if n!=3:raise ValueError('Unexpected fragment interface')
    body,n=re.subn(r'\bvoid\s+main\s*\(\s*\)',f'void rg_{tag}_main()',body)
    if n!=1:raise ValueError('Unexpected main')
    body=re.sub(r'\btexture\s*\(\s*Source\s*,', 'rg_texture(',body)
    for a,b in [('params',f'rg_{tag}_params'),('global','rg_sizes'),('vTexCoord','rg_uv'),('FragColor','rg_color')]:body=re.sub(r'\b'+a+r'\b',b,body)
    if re.search(r'\b(?:Source|texture|layout|gl_FragCoord)\b',re.sub(r'//[^\n]*|/\*.*?\*/','',body,flags=re.S)):raise ValueError('Unsupported shader operation')
    # Keep upstream algorithms and defaults; tune only explicit profile parameters.
    typ=f'RG_{tag}_Params'; var=f'rg_{tag}_params'
    fields=''.join('float '+name+';' for name in names)
    def assign(name,value):return f'{var}.{name}={value};'
    init=''.join(assign(name,format(float(values[name]),'.9f')) for name in names)
    overrides=({'easy':{ 'MASK_STRENGTH','SCANLINE_STRENGTH'},'lottes':{'warpX','warpY','shadowMask','maskDark','maskLight','hardScan'}})[tag]
    if not overrides.issubset(names):raise ValueError('Missing profile parameters')
    return f'\n// Upstream {SOURCES[tag]}, locally adapted; see cached original.\nstruct {typ} {{{fields}}};\n{typ} {var};\n'+body+f'\nvoid rg_{tag}_init(){{{init}}}\n'

def cache_sources(cache,fetch=True):
    cache.mkdir(parents=True,exist_ok=True)
    result={}
    for tag,name in SOURCES.items():
        path=cache/name
        if path.is_file():
            try:adapt(path.read_text(encoding='utf-8-sig'),tag)
            except (ValueError,UnicodeError):
                if not fetch:raise
                path.rename(path.with_name(path.name+'.invalid-'+str(time.time_ns())))
        if not path.is_file() and fetch:
            request=urllib.request.Request(BASE+name,headers={'User-Agent':'RunAndGunRecomp/0.0.72'})
            with urllib.request.urlopen(request,timeout=12) as response:raw=response.read(256*1024+1)
            if len(raw)>256*1024:raise ValueError('Shader too large')
            adapt(raw.decode('utf-8-sig'),tag)
            tmp=path.with_suffix('.tmp');tmp.write_bytes(raw);os.replace(tmp,path)
        raw=path.read_bytes(); adapt(raw.decode('utf-8-sig'),tag);result[tag]=raw
    return result

def assemble(template,sources):
    if set(sources)!=set(SOURCES):raise ValueError('Missing shader')
    return template.replace('// RG_SLANG_INSERT', '\n#define RG_HAS_SLANG 1\n'+''.join(adapt(sources[t].decode('utf-8-sig'),t) for t in SOURCES))
