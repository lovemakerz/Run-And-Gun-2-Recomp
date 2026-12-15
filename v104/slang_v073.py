"""Known Libretro single-pass adapters. Not a generic Slang preset runtime."""
import os,re,shutil,urllib.request,time
from pathlib import Path
import slang_v072 as previous
BASE=previous.BASE
SOURCES={**previous.SOURCES,'aperture':'crt-aperture.slang','pi':'crt-pi.slang','mini':'crt-nes-mini.slang'}
SHADER_BITS={tag:1<<i for i,tag in enumerate(SOURCES)}

def adapt(src,tag):
    if tag in previous.SOURCES:
        body=previous.adapt(src,tag)
        if tag=='lottes':body=body.replace('rg_texture(', 'rg_texture_black(')
        # Avoid macro collisions between independently adapted fragment stages.
        macros=re.findall(r'^\s*#define\s+(\w+)',body,re.M)
        return body+'\n'+''.join('#undef '+m+'\n' for m in dict.fromkeys(macros))
    if tag not in SOURCES:raise ValueError('Unknown shader')
    if src.count('#pragma stage fragment')!=1:raise ValueError('Unsupported fragment layout')
    block=re.search(r'layout\s*\(push_constant\)\s*uniform\s+\w+\s*\{([^}]+)\}\s*(\w+)\s*;',src,re.S)
    if not block:raise ValueError('Unsupported push constants')
    names=re.findall(r'\bfloat\s+(\w+)\s*;',block[1]);values=dict(re.findall(r'^\s*#pragma parameter\s+(\w+)\s+"[^"]*"\s+([-+0-9.eE]+)\s+',src,re.M))
    if not names or set(names)!=set(values):raise ValueError('Unexpected parameter list')
    body=src.split('#pragma stage fragment',1)[1]
    body,n=re.subn(r'^\s*layout[^\n]*\b(?:vTexCoord|FragColor|Source|filterWidth)\s*;\s*$', '',body,flags=re.M)
    if n!=(4 if tag=='pi' else 3):raise ValueError('Unexpected fragment interface')
    if tag=='aperture':
        # The common helper functions precede the vertex stage in this source.
        helpers=src.split('#pragma stage vertex',1)[0];start=helpers.find('#define FIX(')
        if start<0:raise ValueError('Missing Aperture helpers')
        body=helpers[start:]+'\n'+body
        body=re.sub(r'\bsampler2D\s+tex\s*,\s*','',body)
        body=re.sub(r'\b(get_color_matrix|filter_gaussian|filter_lanczos)\s*\(\s*(?:tex|Source)\s*,',r'\1(',body)
        body=re.sub(r'\btexture\s*\(\s*tex\s*,','rg_texture_linear(',body)
        # Prefix helpers, including overloaded names shared with EasyMode.
        for name in ('get_color_matrix','blur','filter_gaussian','filter_lanczos','get_scanline_weight','get_mask_weight'):
            body=re.sub(r'\b'+name+r'\b','rg_ap_'+name,body)
        body=body.replace('floor(params.OutputSize.y * params.SourceSize.w)','max(1.0, floor(params.OutputSize.y * params.SourceSize.w))')
    if tag=='pi':
        # Flat CRT-Pi: disable its separate distortion (only Lottes Curve has geometry).
        body=re.sub(r'^\s*#define\s+CURVATURE\s*$', '',body,flags=re.M)
        body=re.sub(r'\bfilterWidth\b','(rg_sizes.SourceSize.y * rg_sizes.OutputSize.w / 3.0)',body)
    body,n=re.subn(r'\bvoid\s+main\s*\(\s*\)',f'void rg_{tag}_main()',body)
    if n!=1:raise ValueError('Unexpected main')
    body=re.sub(r'\btexture\s*\(\s*Source\s*,','rg_texture_linear(' if tag=='pi' else 'rg_texture(',body)
    # The source sizes may be in push constants (Aperture/Mini) or UBO (Pi).
    original=block[2];var=f'rg_{tag}_params';typ=f'RG_{tag}_Params'
    for key in ('SourceSize','OriginalSize','OutputSize'):
        body=re.sub(r'\b'+original+r'\s*\.\s*'+key+r'\b','rg_sizes.'+key,body)
    for a,b in [(original,var),('global','rg_sizes'),('vTexCoord','rg_uv'),('FragColor','rg_color')]:body=re.sub(r'\b'+a+r'\b',b,body)
    stripped=re.sub(r'//[^\n]*|/\*.*?\*/','',body,flags=re.S)
    if re.search(r'\b(?:Source|texture|sampler2D|layout|gl_FragCoord|FrameCount)\b',stripped):raise ValueError('Unsupported shader operation')
    required={'aperture':{'MASK_STRENGTH','GLOW_HALATION','SCANLINE_SIZE_MIN','SCANLINE_SIZE_MAX'},'pi':{'MASK_BRIGHTNESS','SCANLINE_WEIGHT','SCANLINE_GAP_BRIGHTNESS'},'mini':{'INTENSITY','BRIGHTBOOST'}}[tag]
    if not required.issubset(names):raise ValueError('Missing profile parameters')
    macros=re.findall(r'^\s*#define\s+(\w+)',body,re.M)
    fields=''.join('float '+name+';' for name in names)
    init=''.join(f'{var}.{name}={float(values[name]):.9f};' for name in names)
    return f'\n// Upstream {SOURCES[tag]} adapted locally; original in cache.\nstruct {typ} {{{fields}}};\n{typ} {var};\n'+body+f'\nvoid rg_{tag}_init(){{{init}}}\n'+''.join('#undef '+m+'\n' for m in dict.fromkeys(macros))

def cache_sources(cache,fetch=True,legacy=None,log=None):
    cache.mkdir(parents=True,exist_ok=True);result={};messages=[]
    for tag,name in SOURCES.items():
        path=cache/name
        try:
            if not path.exists() and legacy and (legacy/name).is_file():
                raw=(legacy/name).read_bytes();adapt(raw.decode('utf-8-sig'),tag);shutil.copyfile(legacy/name,path)
            if path.is_file():
                try:adapt(path.read_text(encoding='utf-8-sig'),tag)
                except (ValueError,UnicodeError):
                    if not fetch:raise
                    path.rename(path.with_name(path.name+'.invalid-'+str(time.time_ns())))
            if not path.is_file() and fetch:
                request=urllib.request.Request(BASE+name,headers={'User-Agent':'RunAndGunRecomp/0.0.73'})
                with urllib.request.urlopen(request,timeout=12) as response:raw=response.read(256*1024+1)
                if len(raw)>256*1024:raise ValueError('Shader too large')
                adapt(raw.decode('utf-8-sig'),tag)
                tmp=path.with_suffix('.tmp');tmp.write_bytes(raw);os.replace(tmp,path)
            raw=path.read_bytes();adapt(raw.decode('utf-8-sig'),tag);result[tag]=raw;messages.append(tag+': OK')
        except Exception as e:messages.append(tag+': '+str(e))
    if log:log.write_text('\n'.join(messages)+'\n',encoding='utf-8')
    return result

def assemble(template,sources):
    if not set(sources).issubset(SOURCES):raise ValueError('Unknown shader')
    return template.replace('// RG_SLANG_INSERT','\n'+''.join('#define RG_HAS_'+t.upper()+' 1\n'+adapt(sources[t].decode('utf-8-sig'),t) for t in SOURCES if t in sources))

def compile_catalog(template,sources,stage,logs,compiler,command,root):
    """Compile baseline first, then accept each module only after successful compilation.
    A failure cannot overwrite the last successful SPIR-V or mislabel an effect."""
    accepted={};shader_path=stage/'crt_adapted.comp';trial=stage/'crt_trial.spv';output=stage/'crt.spv'
    def compile_one(candidate,label):
        shader_path.write_text(assemble(template,candidate),encoding='utf-8');trial.unlink(missing_ok=True)
        command([compiler,'-V','--target-env','vulkan1.0','-S','comp','-o',str(trial.resolve()),str(shader_path.resolve())],logs/('compilation_shader_'+label+'.log'),cwd=root)
        raw=trial.read_bytes()
        if len(raw)<20 or len(raw)%4 or raw[:4]!=b'\x03\x02\x23\x07':raise ValueError('Invalid SPIR-V')
        os.replace(trial,output)
    compile_one({},'internal')
    for tag in SOURCES:
        if tag not in sources:continue
        candidate={**accepted,tag:sources[tag]}
        try:compile_one(candidate,tag);accepted=candidate
        except Exception as e:(logs/('slang_'+tag+'_error.log')).write_text(str(e)+'\n',encoding='utf-8')
    shader_path.write_text(assemble(template,accepted),encoding='utf-8');trial.unlink(missing_ok=True)
    return list(accepted)
