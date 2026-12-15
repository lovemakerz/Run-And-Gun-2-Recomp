#!/usr/bin/env python3
"""Local Windows preparation with V098 factory preferences and V081 BIOS audit."""
import argparse, hashlib, json, os, re, shutil, subprocess, sys, tempfile, time, traceback
from pathlib import Path
from audit import read_archives
from portable_v078 import exclusive, migrate, prepare_eeprom, atomic_bytes
from language_v083 import read_language, remember_language
from controls_settings_v098 import read as read_controls, remember as remember_controls
from catalogue_v087 import CACHE as SHADER_CACHE, runtime_environment, runtime_valid, quarantine
from slang_v073 import cache_sources, assemble, SOURCES, SHADER_BITS, compile_catalog
from lancer_interactif_v053 import digest, fingerprint
ROOT=Path(__file__).resolve().parent
NAMES=('rungun.zip',)
ASSETS=('main_image.bin','eeprom.bin','z80_rom.bin','samples.bin','terrain.bin','sprites.bin','text.bin')
ARGS=('main_image.bin','eeprom.bin','z80_rom.bin','samples.bin','palette.ppm','video_state.bin','video_checkpoint.bin','video_intro.bin')
EXE='RunAndGun.exe' if os.name=='nt' else 'RunAndGun'

def save(path,obj):
    path.write_text(json.dumps(obj,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')

def signature(roms,cc,shader_sources=None):
    s=fingerprint(roms,cc)
    s['schema']=98
    for name in ('live_v098.c','ui_v098.h','menu_v088.h','language_v088.h','preview_v089.h','crt_vulkan_v087.h','multipass_v087.h','multipass_upload_v087.h','multipass_policy_v087.h','controls_v098.h','pixel_pack_v098.h'):
        s['sources_and_roms'][name]=digest(ROOT/name)
    s['sources_and_roms']['sprite_trace_host_v077.inc']=digest(ROOT/'sprite_trace_host_v077.inc')
    s['sources_and_roms']['crowd_host_v070.inc']=digest(ROOT/'crowd_host_v070.inc')
    s['target']=subprocess.check_output([cc,'-dumpmachine'],text=True).strip()
    if os.name=='nt' and not s['target'].startswith('x86_64-w64-mingw32'):
        raise RuntimeError('Compilateur Windows x64 MinGW requis.')
    s['flags']=['-std=c11','-O0','-DRG_LIVE','-Wall','-Wextra']+(['-march=x86-64','-mtune=generic'] if s['target'].startswith('x86_64') else [])+(['-static-libgcc','-D_WIN32_WINNT=0x0A00'] if os.name=='nt' else ['-Werror'])
    s['sources_and_roms']['crt_vulkan_v075.comp']=digest(ROOT/'crt_vulkan_v075.comp')
    s['slang_sources']={tag:hashlib.sha256(raw).hexdigest() for tag,raw in (shader_sources or {}).items()}
    if os.name=='nt':
        shader_compiler=shutil.which('glslang') or shutil.which('glslangValidator')
        if not shader_compiler:raise RuntimeError('Compilateur de shaders Vulkan absent : relancer PREPARER_PC_V089.bat.')
        s['shader_compiler_sha256']=digest(Path(shader_compiler))
    s['multipass_header_sha256']=digest(SHADER_CACHE/'runtime'/'librashader.h') if os.name=='nt' and runtime_valid(SHADER_CACHE) else None
    s['host_flags']=['-O2']+(['-DRG_VULKAN'] if os.name=='nt' else []);s['flags_description']='Generic x86-64 SSE2 baseline (no mandatory SSE3/AVX); CPU dispatch O0; helpers O2, Z80 dispatch O1, host/renderer O2, HD band workers'
    s['libs']=(['-lgdi32','-luser32','-lwinmm'] if os.name=='nt' else ['-lX11','-ldl','-pthread'])+['-lm']
    return s

def valid(folder,s):
    try:
        m=json.loads((folder/'manifest_v098.json').read_text(encoding='utf-8'))
        return m['signature']==s and m['smoke_frames']==120 and set(m['outputs'])=={EXE,*ASSETS} and all(digest(folder/n)==m['outputs'][n] for n in (EXE,*ASSETS))
    except (OSError,ValueError,TypeError,KeyError):return False

def command(args,log,**kw):
    with log.open('wb') as f:
        p=subprocess.run([str(x) for x in args],stdout=f,stderr=subprocess.STDOUT,**kw)
    if p.returncode:
        print('--- '+log.name+' ---',flush=True)
        detail=log.read_text(encoding='utf-8',errors='replace')
        print(detail[-16000:],flush=True)
        # The tail alone can hide the first compiler error under many warnings.
        errors=[line.strip() for line in detail.splitlines() if re.search(r'\b(?:fatal error|error):|undefined reference|multiple definition',line,re.I)]
        if errors:
            print('--- ERREURS BLOQUANTES : '+log.name+' ---',flush=True)
            for line in errors[:12]:print(line,flush=True)
        raise RuntimeError(f'Echec (code {p.returncode}) : {log.name}.'+(f' Premiere erreur : {errors[0]}' if errors else ''))

def display_settings_path():
    return ROOT/'saves'/'display.json'

def read_fullscreen(path):
    try:
        value=json.loads(path.read_text(encoding='utf-8')).get('fullscreen')
        return value if type(value) is bool else True
    except (OSError,ValueError,TypeError,AttributeError):return True

def remember_fullscreen(path,host_log):
    # Persist only the mode confirmed by the window.
    try:
        modes=re.findall(r'^LIVE_DISPLAY_MODE fullscreen=([01])\s*$',host_log.read_text(encoding='utf-8',errors='replace'),re.M)
        if not modes:return
        path.parent.mkdir(parents=True,exist_ok=True)
        with tempfile.NamedTemporaryFile(mode='w',encoding='utf-8',dir=path.parent,delete=False) as f:
            tmp=Path(f.name);json.dump({'fullscreen':modes[-1]=='1'},f)
        try:os.replace(tmp,path)
        finally:tmp.unlink(missing_ok=True)
    except OSError as e:print('Reglage affichage non sauvegarde : '+str(e),flush=True)

def menu_settings_path():
    return display_settings_path().with_name('menu.json')

def read_menu(path):
    defaults={'aspect':1,'crt':3,'strength':70,'volume':100,'resolution':1,'crt_grid':0}
    try:
        data=json.loads(path.read_text(encoding='utf-8'))
        for k,maximum in [('aspect',2),('crt',16),('strength',100),('volume',100),('resolution',3),('crt_grid',1)]:
            v=data.get(k)
            if k=='resolution' and type(v) is int and 1<=v<=6:defaults[k]=min(v,3)
            elif k!='resolution' and type(v) is int and 0<=v<=maximum:defaults[k]=v
    except (OSError,ValueError,TypeError,AttributeError):pass
    return defaults

def read_display_options(path):
    out={'vsync':0,'mp_cap':0}
    try:
        data=json.loads(path.read_text(encoding='utf-8'))
        for k in out:
            v=data.get(k)
            if type(v) is int and 0<=v<=2:out[k]=v
    except (OSError,ValueError,TypeError,AttributeError):pass
    return out

def read_preset_custom(path):
    try:return json.loads(path.read_text(encoding='utf-8')).get('preset_custom') is True
    except (OSError,ValueError,TypeError,AttributeError):return False

def remember_menu(path,host_log,save_aspect=True,preserve_crt=False):
    try:
        matches=re.findall(r'^LIVE_MENU_SETTINGS aspect=([0-2]) crt=(\d{1,2}) strength=(\d{1,3}) volume=(\d{1,3}) resolution=([1-3])(?: crt_grid=([01]))?\s*$',host_log.read_text(encoding='utf-8',errors='replace'),re.M)
        if not matches:return
        aspect,crt,strength,volume,resolution,grid=map(int,(*matches[-1][:-1],matches[-1][-1] or "0"))
        if crt>16 or strength>100 or volume>100:return
        settings=read_menu(path)
        text=host_log.read_text(encoding='utf-8',errors='replace')
        custom=re.findall(r'^LIVE_PRESET_CUSTOM ([01])\s*$',text,re.M)
        settings['preset_custom']=custom[-1]=='1' if custom else read_preset_custom(path)
        settings.update(read_display_options(path))
        display_options=re.findall(r'^LIVE_DISPLAY_OPTIONS vsync=([0-2]) mp_cap=([0-2])\s*$',text,re.M)
        if display_options:settings.update(zip(('vsync','mp_cap'),map(int,display_options[-1])))
        settings.update(strength=strength,volume=volume,resolution=resolution,crt_grid=grid)
        if not preserve_crt or any(int(m[1])!=3 for m in matches) or "LIVE_MENU_RESET" in text or "LIVE_GRAPHICS_PRESET_APPLIED" in text:settings['crt']=crt
        if save_aspect or 'LIVE_GRAPHICS_PRESET_APPLIED' in text or 'LIVE_MENU_RESET' in text:settings['aspect']=aspect
        path.parent.mkdir(parents=True,exist_ok=True)
        with tempfile.NamedTemporaryFile(mode='w',encoding='utf-8',dir=path.parent,delete=False) as f:
            tmp=Path(f.name);json.dump(settings,f)
        try:os.replace(tmp,path)
        finally:tmp.unlink(missing_ok=True)
    except OSError as e:print('Reglages menu non sauvegardes : '+str(e),flush=True)

def run_game(folder,log,smoke=False,dry=False,silent=False,wide=False,force_wide=False,original_edges=False,original_scenery=False,pad_unfocused=False,original_multipart=False,original_projected=False,original_crowd=False,menu_default=False,no_crt=False):
    env={k:v for k,v in os.environ.items() if not k.upper().startswith('RUNGUN_')}
    env.update(RUNGUN_PCM_ADVANCE='1',RUNGUN_LIVE='headless' if smoke else 'window',RUNGUN_AUDIO_LIVE='0' if smoke or silent else '1',RUNGUN_REVERB='0' if dry else '1',RUNGUN_WIDE='0' if smoke else ('2' if force_wide else ('1' if wide else '0')),RUNGUN_GFX_TERRAIN='terrain.bin',RUNGUN_GFX_SPRITES='sprites.bin',RUNGUN_GFX_TEXT='text.bin')
    if original_edges:env['RUNGUN_EDGE_EXTEND']='0'
    if original_scenery:env['RUNGUN_SCENERY_MARGIN']='0'
    if original_multipart:env['RUNGUN_MULTIPART_MARGIN']='0'
    if original_projected:env['RUNGUN_PROJECTED_SCENERY']='0'
    if original_crowd:env['RUNGUN_CROWD_EXTEND']='0'
    if not smoke:env['RUNGUN_SPRITE_MARK_PREFIX']=str(log.parent.resolve()/'sprite_capture')
    if pad_unfocused:env['RUNGUN_PAD_FULLSCREEN_UNFOCUSED']='1'
    if smoke:env.update(RUNGUN_LIVE_LIMIT='120',RUNGUN_LIVE_SAMPLE='1')
    if not smoke and os.name=='nt':
        controls=read_controls(ROOT/'saves'/'controls.json')
        env['RUNGUN_CONTROLS']=' '.join(map(str,controls))
        env['RUNGUN_AUDIO_BUFFER']=str(controls[1])
        env['RUNGUN_FULLSCREEN']='1' if read_fullscreen(display_settings_path()) else '0'
        cfg=read_menu(menu_settings_path())
        display_options=read_display_options(menu_settings_path())
        env.update(RUNGUN_VSYNC=str(display_options['vsync']),RUNGUN_MP_CAP=str(display_options['mp_cap']))
        env['RUNGUN_PRESET_CUSTOM']='1' if read_preset_custom(menu_settings_path()) else '0'
        env['RUNGUN_LANGUAGE']=str(read_language(ROOT/'saves'/'language.json'))
        manifest=json.loads((folder/'manifest_v098.json').read_text(encoding='utf-8'))
        advanced=runtime_environment(saves=ROOT/'saves') if manifest.get('multipass_host') and not no_crt else {}
        env.update(advanced)
        preserve_crt=cfg['crt']>=12 and f"RUNGUN_MP_{cfg['crt']}" not in advanced
        if preserve_crt:cfg['crt']=3
        env.update(RUNGUN_CRT=str(0 if no_crt else cfg['crt']),RUNGUN_CRT_STRENGTH=str(cfg['strength']),RUNGUN_VOLUME=str(cfg['volume']),RUNGUN_RESOLUTION=str(1 if no_crt else cfg['resolution']),RUNGUN_CRT_GRID=str(cfg['crt_grid']))
        if menu_default:env['RUNGUN_WIDE']=str(cfg['aspect'])
    args=list(ARGS)
    if not smoke:
        nv=prepare_eeprom(ROOT/'saves',folder/'eeprom.bin')
        args[1]=os.path.relpath(nv,folder)
        env['RUNGUN_EEPROM_SAVE']=args[1]
    start=time.perf_counter()
    error_log=log.with_name(log.stem+'_hote.log')
    with log.open('wb') as stdout,error_log.open('wb') as stderr:
        proc=subprocess.run([str(folder.resolve()/EXE),*args],stdout=stdout,stderr=stderr,cwd=folder,env=env,timeout=90 if smoke else None)
    if not smoke and os.name=='nt':
        remember_controls(ROOT/'saves'/'controls.json',error_log)
        remember_fullscreen(display_settings_path(),error_log)
        remember_language(ROOT/'saves'/'language.json',error_log)
        if not no_crt:
            remember_menu(menu_settings_path(),error_log,menu_default,preserve_crt)
            text=error_log.read_text(encoding='utf-8',errors='replace')
            for mode in set(re.findall(r'^LIVE_MULTIPASS_FALLBACK mode=(\d+) ',text,re.M)):
                quarantine(ROOT/'saves',int(mode))
    if not smoke and "EEPROM_SAVE_FAILED" in error_log.read_text(encoding="utf-8",errors="replace"):
        print("Attention : une sauvegarde BIOS a echoue. Voir le diagnostic EEPROM.",flush=True)
    data=log.read_text(encoding="utf-8",errors="replace")
    z80_stop=re.search(r"^Z80_STOP PC=([0-9a-fA-F]+).*?REASON=(.+)$",data,re.M)
    if z80_stop:
        raise RuntimeError(f"Arret Z80 0x{z80_stop[1].upper()} : {z80_stop[2].strip()}. Rapport automatique a transmettre.")
    if proc.returncode:
        data=log.read_text(encoding='utf-8',errors='replace')
        stop=re.search(r'^STOP PC=([0-9a-fA-F]+).*?REASON=(.+)$',data,re.M)
        if not stop and not smoke and os.name=='nt' and not no_crt:
            text=error_log.read_text(encoding='utf-8',errors='replace')
            modes=re.findall(r'^LIVE_MENU_SETTINGS aspect=[0-2] crt=(\d{1,2}) ',text,re.M)
            if modes and 12<=int(modes[-1])<=16 and 'LIVE_MULTIPASS_' in text:
                quarantine(ROOT/'saves',int(modes[-1]))
                print('Preset multipasse desactive pour le prochain demarrage apres un arret anormal. Reessayer depuis le catalogue.',flush=True)
        if stop:
            if stop[2].strip()=='untranslated indirect target':
                raise RuntimeError(f'Routine 68000 non traduite 0x{stop[1].upper()} ; arret de securite (code {proc.returncode}). Rapport automatique a transmettre.')
            raise RuntimeError(f'Arret moteur 0x{stop[1].upper()} : {stop[2].strip()} (code {proc.returncode}).')
        raise RuntimeError(f'Arret inattendu (code {proc.returncode}) : {log.name}, {error_log.name}.')
    with log.open('a',encoding='utf-8') as f:f.write(f'\nHOST_WALL_SECONDS {time.perf_counter()-start:.3f}\n')
    data=log.read_text(encoding='utf-8',errors='replace')
    if smoke and not re.search(r'^LIVE END frame=120 rendered=120\s*$',data,re.M):raise RuntimeError('Test de demarrage incomplet (120 images attendues).')
    if not smoke and 'LIVE END user quit' not in data:raise RuntimeError('Arret du jeu non confirme comme normal ; consulter jeu.log.')

def build(roms,cc,out,logs,rebuild=False):
    missing=[n for n in NAMES if not (roms/n).is_file()]
    if missing:raise RuntimeError('ZIP manquants dans roms : '+', '.join(missing))
    print('[1/4] Verification ROM (inventaire et CRC)...',flush=True)
    report,archives=read_archives(roms)
    shader_sources={}
    if os.name=='nt':
        try:
            print('Chargement du catalogue CRT Libretro...',flush=True)
            shader_sources=cache_sources(ROOT/'shader_sources_v073', legacy=ROOT/'shader_sources_v072', log=logs/'slang_download.log')
            save(logs/'slang_sources.json',{tag:{'file':SOURCES[tag],'sha256':hashlib.sha256(raw).hexdigest()} for tag,raw in shader_sources.items()})
        except Exception as e:
            (logs/'slang_download.log').write_text(str(e)+'\n',encoding='utf-8')
            print('Shaders Libretro indisponibles : CRT Vulkan de secours.',flush=True)
    s=signature(roms,cc,shader_sources);save(logs/'configuration.json',{'signature':s,'rom_counts':{n:len(v['files']) for n,v in report.items()}})
    key=hashlib.sha256(json.dumps(s,sort_keys=True).encode()).hexdigest()[:20]
    out.mkdir(parents=True,exist_ok=True);folder=out/('build-'+key)
    if not rebuild and valid(folder,s):
        print('[2/4] Compilation deja validee.\n[3/4] Integrite des fichiers : OK.',flush=True);return folder,True
    if shutil.disk_usage(out).free<2*1024**3:raise RuntimeError('Prevoir 2 Go libres pour la compilation.')
    stage=Path(tempfile.mkdtemp(prefix='preparation-',dir=out))
    try:
        r=archives['rungun.zip'];sprites=bytearray(0x800000)
        for i,n in enumerate(('247-a11','247-a08','247-a09','247-a10')):
            sprites[2*i::8]=r[n][::2];sprites[2*i+1::8]=r[n][1::2]
        for n,b in [('terrain.bin',r['247a13']),('sprites.bin',sprites),('text.bin',r['247-a12'])]:(stage/n).write_bytes(b)
        print('[2/4] Traduction statique CPU...',flush=True)
        command([sys.executable,ROOT/'native_v098.py','--roms',roms.resolve(),'--out',stage.resolve()],logs/'traduction.log',cwd=ROOT)
        a=json.loads((stage/'audit.json').read_text(encoding='utf-8'))
        if (a['m68_translated'],a['z80_translated'])!=(49993,6042):raise RuntimeError('Nombre inattendu de blocs traduits.')
        print('[3/4] Compilation C (peut prendre plusieurs minutes)...',flush=True)
        def rel(p):
            try:return os.path.relpath(p,ROOT)
            except ValueError:return str(p)
        if os.name=='nt':
            shader_compiler=shutil.which('glslang') or shutil.which('glslangValidator')
            template=(ROOT/'crt_vulkan_v075.comp').read_text(encoding='utf-8')
            shader_ready=compile_catalog(template,shader_sources,stage,logs,shader_compiler,command,ROOT)
            print('CRT Vulkan : '+(', '.join(shader_ready) if shader_ready else 'filtres internes'),flush=True)
            save(logs/'shader_status.json',{'slang_ready':bool(shader_ready),'profiles':shader_ready,'unavailable':sorted(set(SOURCES)-set(shader_ready))})
            mask=sum(SHADER_BITS[t] for t in shader_ready)
            import struct
            raw=(stage/'crt.spv').read_bytes()
            if len(raw)<20 or len(raw)%4 or raw[:4]!=b'\x03\x02\x23\x07':raise RuntimeError('SPIR-V invalide.')
            words=struct.unpack('<'+str(len(raw)//4)+'I',raw)
            (stage/'crt_spirv_v075.h').write_text('#include <stdint.h>\n#define RG_SLANG_MASK '+str(mask)+'\nstatic const uint32_t rg_crt_spirv[]={'+','.join(hex(x)+'u' for x in words)+'};\n',encoding='ascii')
        # Isolate the experimental host. A failed Vulkan/C-API build cannot prevent the validated host from running.
        multipass_host=False
        if s['multipass_header_sha256']:
            try:
                command([cc,*s['flags'],*s['host_flags'],'-DRG_MULTIPASS','-I','.','-I',rel(stage),'-I',rel(SHADER_CACHE/'runtime'),'-c','live_v098.c','-o',rel(stage/'host.o')],logs/'compilation_host_multipass.log',cwd=ROOT)
                multipass_host=True
            except Exception as e:
                print('Multipass host unavailable; standard Vulkan retained: '+str(e),flush=True)
                (logs/'multipass_build_error.log').write_text(str(e)+'\n',encoding='utf-8')
        if not multipass_host:
            command([cc,*s['flags'],*s['host_flags'],'-I','.','-I',rel(stage),'-c','live_v098.c','-o',rel(stage/'host.o')],logs/'compilation_host.o.log',cwd=ROOT)
        save(logs/'multipass_host.json',{'requested':bool(s['multipass_header_sha256']),'compiled':multipass_host})
        for source, obj, flags in [(stage/'combined_generated.c','cpu.o',s['flags']), (ROOT/'renderer_v060.c','renderer.o',s['flags']+s['host_flags']), (ROOT/'renderer_wide_v077.c','wide.o',s['flags']+s['host_flags'])]:
            command([cc,*flags,'-I','.','-I',rel(stage),'-c',rel(source),'-o',rel(stage/obj)],logs/('compilation_'+obj+'.log'),cwd=ROOT)
        command([cc,*( ['-static-libgcc'] if os.name=='nt' else []),*[rel(stage/n) for n in ('cpu.o','renderer.o','wide.o','host.o')],'-o',rel(stage/EXE),*s['libs']],logs/'compilation.log',cwd=ROOT)
        for n in ('cpu.o','renderer.o','wide.o','host.o'):(stage/n).unlink()
        print('Test de demarrage : 120 images...',flush=True)
        run_game(stage,logs/'smoke.log',smoke=True)
        save(stage/'manifest_v098.json',{'signature':s,'smoke_frames':120,'multipass_host':multipass_host,'outputs':{n:digest(stage/n) for n in (EXE,*ASSETS)}})
        if not valid(stage,s):raise RuntimeError('Controle final invalide.')
        if folder.exists():folder.rename(out/(folder.name+'-ancien-'+str(time.time_ns())))
        stage.rename(folder);return folder,False
    except BaseException:
        shutil.rmtree(stage,ignore_errors=True)
        raise

def main():
    p=argparse.ArgumentParser();p.add_argument('--roms',type=Path,default=ROOT/'roms');p.add_argument('--out',type=Path,default=ROOT/'jeu_local_v098');p.add_argument('--logs',type=Path,default=ROOT/'diagnostics_v098'/'dernier');p.add_argument('--cc');p.add_argument('--build-only',action='store_true');p.add_argument('--bios-audit',action='store_true');p.add_argument('--rebuild',action='store_true');p.add_argument('--silent',action='store_true');p.add_argument('--dry',action='store_true');p.add_argument('--wide',action='store_true');p.add_argument('--menu-default',action='store_true');p.add_argument('--no-crt',action='store_true');p.add_argument('--force-wide',action='store_true');p.add_argument('--original-edges',action='store_true');p.add_argument('--original-scenery',action='store_true');p.add_argument('--pad-unfocused',action='store_true');p.add_argument('--original-multipart',action='store_true');p.add_argument('--original-projected',action='store_true');p.add_argument('--original-crowd',action='store_true');a=p.parse_args()
    logs=a.logs.resolve();logs.mkdir(parents=True,exist_ok=True);result={'version':'0.0.98','status':'error','mode':'audit_bios' if a.bios_audit else ('preparation' if a.build_only else 'jeu')}
    try:
        cc=a.cc or shutil.which('gcc')
        if not cc:raise RuntimeError('GCC introuvable.')
        folder,reused=build(a.roms.resolve(),cc,a.out.resolve(),logs,a.rebuild);result.update(build=str(folder),cache_reused=reused,smoke_frames=120,multipass_host=json.loads((folder/'manifest_v098.json').read_text(encoding='utf-8')).get('multipass_host',False))
        if os.name=='nt':
            ready=runtime_environment(saves=ROOT/'saves')
            print('Multipass host: '+('compiled' if result['multipass_host'] else 'standard fallback')+'; installed/eligible presets: '+str(sum(k.startswith('RUNGUN_MP_') and k[10:].isdigit() for k in ready)),flush=True)
            if ready and not result['multipass_host']:
                print('Multipass unavailable: see compilation_host_multipass.log; use REPARER_V089.bat to retry compilation.',flush=True)
        if a.bios_audit:
            from verifier_bios_v081 import verify
            report=verify(folder,logs)
            result.update(bios_audit_passed=report['passed'],bios_audit_total=report['total'])
        elif a.build_only:print('[4/4] Preparation terminee. Tu peux lancer PUBLIER_V098.vbs.',flush=True)
        else:
            print('[4/4] Fleches, Z/X/C, 5 = credit, Entree = Start, Echap = menu pause, Alt+Entree = plein ecran (Windows), F4 = forcer 16:9 / 4:3, F5 = 16:9 automatique en match, F6 = capturer un defaut graphique (4 max). Xbox : stick/croix, A/B/X, View, Menu. Menu+View = pause, A = valider, B = retour.',flush=True)
            with exclusive(ROOT/'saves'):
                migrate(ROOT/'saves',read_menu,read_fullscreen)
                run_game(folder,logs/'jeu.log',dry=a.dry,silent=a.silent,wide=a.wide,force_wide=a.force_wide,original_edges=a.original_edges,original_scenery=a.original_scenery,pad_unfocused=a.pad_unfocused,original_multipart=a.original_multipart,original_projected=a.original_projected,original_crowd=a.original_crowd,menu_default=a.menu_default,no_crt=a.no_crt)
        result['status']='ok';return 0
    except Exception as e:
        result['error']=str(e);(logs/'erreur.log').write_text(traceback.format_exc(),encoding='utf-8');print('ERREUR : '+str(e),flush=True);return 1
    finally:save(logs/'resultat.json',result)
if __name__=='__main__':sys.exit(main())
