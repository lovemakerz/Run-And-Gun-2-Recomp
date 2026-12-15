"""Creator-side only: build a ROM-free player package from V098 audited engine and V098 UI."""
import argparse,hashlib,io,json,os,re,shutil,subprocess,sys,tempfile,time,zipfile
from pathlib import Path
from release_audit_v100 import verify as verify_cpu
import audit,lancer_pc_v098 as base,catalogue_v087 as cat,slang_v073 as slang
from cache_v098 import reuse
from sdl_bundle_v098 import install as install_sdl, LICENSE_SHA as SDL_LICENSE_SHA
from release_assets_v090 import make_assets,rom_manifest,sha,ASSETS
ROOT=Path(__file__).resolve().parent
PY_VERSION='3.14.9'
PY_SHA='3c01d7cfc666f746a6f064f60fb2156ab0ec464d3d738ab796371a46a9bb24a2'
PY_URL=f'https://www.python.org/ftp/python/{PY_VERSION}/python-{PY_VERSION}-embed-amd64.zip'
MODULES=('player_v100.py','release_assets_v090.py','audit.py','portable_v078.py','language_v083.py','catalogue_v087.py','slang_v073.py','slang_v072.py','lancer_interactif_v053.py','lancer_pc_v098.py','controls_settings_v098.py')

def bundled_python(dest,cache):
    p=cache/'python-embed.zip';cache.mkdir(parents=True,exist_ok=True)
    if not p.is_file() or sha(p.read_bytes())!=PY_SHA:
        raw=cat.fetch(PY_URL,40*1024*1024)
        if sha(raw)!=PY_SHA:raise ValueError('Python official SHA-256 mismatch')
        cat.atomic_bytes(p,raw)
    dest.mkdir(parents=True)
    with zipfile.ZipFile(p) as z:
        for f in z.infolist():
            if f.is_dir():continue
            if '/' in f.filename or '\\' in f.filename or Path(f.filename).name!=f.filename or f.filename in ('.','..'):raise ValueError('Unexpected Python bundle path')
            (dest/f.filename).write_bytes(z.read(f))
    if not (dest/'pythonw.exe').is_file():raise RuntimeError('Python GUI runtime missing')
    pth=next(dest.glob('python*._pth'))
    pth.write_text(pth.read_text(encoding='utf-8').rstrip()+'\n..\n',encoding='utf-8')

def add_dependencies(cc,files,python,logs):
    """Copy only imported non-system DLLs from the actual compiler or Python distribution."""
    bin=Path(cc).resolve().parent;objdump=bin/'objdump.exe'
    if not objdump.is_file():raise RuntimeError('objdump.exe introuvable dans MSYS2')
    system=Path(os.environ['SystemRoot'])/'System32';seen=set();report={}
    todo=list(files)
    while todo:
        p=todo.pop();key=str(p).lower()
        if key in seen:continue
        seen.add(key)
        txt=subprocess.check_output([str(objdump),'-p',str(p)],text=True,errors='replace')
        deps=re.findall(r'^\s*DLL Name:\s*(\S+)',txt,re.M);report[str(p.relative_to(logs.parent)) if p.is_relative_to(logs.parent) else str(p)]=deps
        for name in deps:
            low=name.lower()
            if low.startswith(('api-ms-win-','ext-ms-win-')) or (p.parent/name).is_file() or (p.parent/low).is_file():continue
            candidate=next((x for x in (bin/name,bin/low,python/name,python/low) if x.is_file()),None)
            if candidate:
                target=p.parent/name;shutil.copy2(candidate,target);todo.append(target)
            elif (system/name).is_file() or (system/low).is_file():continue
            else:raise RuntimeError('DLL non resolue : '+name+' ('+p.name+')')
    (logs/'dll_imports.json').write_text(json.dumps(report,indent=2),encoding='utf-8')

def copy_catalog(dest):
    if set(cat.installed())!=set(cat.PRESETS):raise RuntimeError('Le catalogue ne contient pas les cinq presets verifies')
    dest.mkdir(parents=True)
    shutil.copytree(cat.CACHE/'runtime',dest/'runtime')
    for mode in cat.PRESETS:
        meta=cat.read_json(cat.CACHE/'installed'/f'{mode}.json')
        src=cat.CACHE/'upstream'/meta['commit'];out=dest/'upstream'/meta['commit']
        for rel in meta['files']:
            p=cat.local(out,rel);p.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(cat.local(src,rel),p)
        target=dest/'installed'/f'{mode}.json';target.parent.mkdir(exist_ok=True);shutil.copy2(cat.CACHE/'installed'/f'{mode}.json',target)
    if set(cat.installed(dest))!=set(cat.PRESETS):raise RuntimeError('Catalogue copie incomplet')

def verify_zip(path):
    forbidden={n.lower() for n in ASSETS}|{'rungun.zip','rungun2.zip','konamigx.zip','rungun.nv','combined_generated.c','cpu.o','host.o'}|{x.lower() for group in audit.EXPECTED.values() for x in group}
    with zipfile.ZipFile(path) as z:
        if z.testzip() is not None:raise RuntimeError('Archive CRC invalide')
        names=z.namelist()
        from pathlib import PurePosixPath
        if len(set(names))!=len(names) or any('\\' in n or ':' in n or PurePosixPath(n).is_absolute() or '..' in PurePosixPath(n).parts for n in names):raise RuntimeError('Chemins ZIP invalides')
        roots={PurePosixPath(n).parts[0] for n in names if PurePosixPath(n).parts}
        if len(roots)!=1:raise RuntimeError('Un seul dossier racine attendu')
        root=next(iter(roots))
        required=('RunAndGun.exe','Diagnostic_Performance.exe','app/player_v100.py','app/python/pythonw.exe','app/engine/RunAndGun.exe','app/engine/SDL2.dll','app/engine/SDL2_LICENSE.txt','app/engine/release_manifest.json','roms/LISEZ_MOI.txt','saves/LISEZ_MOI.txt')
        if any(root+'/'+n not in names for n in required):raise RuntimeError('Distribution V104 incomplete')
        if sha(z.read(root+'/app/engine/SDL2_LICENSE.txt'))!=SDL_LICENSE_SHA:raise RuntimeError('Licence officielle SDL2 absente ou alteree dans le ZIP joueur')
        if any(Path(n).name.lower() in forbidden for n in names):raise RuntimeError('Archive contient une donnee ROM interdite')
        if not any(n.endswith('/RunAndGun.exe') and n.count('/')==1 for n in names):raise RuntimeError('Lanceur absent')
        if any('/saves/' in n and not n.endswith('/LISEZ_MOI.txt') for n in names):raise RuntimeError('Sauvegarde privee incluse')

def test_archive(path,romdir,logs):
    # Exercise exact ZIP payload, with only the player's ROM and bundled runtime.
    verify_zip(path)
    with tempfile.TemporaryDirectory(prefix='rg93-',dir=logs.parent) as tmp:
        with zipfile.ZipFile(path) as z:z.extractall(tmp)
        root=next(Path(tmp).iterdir())
        shutil.copy2(romdir/'rungun.zip',root/'roms'/'rungun.zip')
        env={k:v for k,v in os.environ.items() if not k.upper().startswith(('PYTHON','RUNGUN_'))}
        win=Path(os.environ['SystemRoot']);env['PATH']=str(win/'System32')+os.pathsep+str(win)
        result=None
        try:
            result=subprocess.run([str(root/'RunAndGun.exe'),'--self-test'],cwd=root,env=env,timeout=360,creationflags=subprocess.CREATE_NO_WINDOW)
        finally:
            dest=logs/'player_selftest'/time.strftime('%Y%m%d_%H%M%S');dest.mkdir(parents=True,exist_ok=True)
            for f in (root/'diagnostics').rglob('*'):
                if f.is_file() and f.suffix in ('.log','.zip'):shutil.copy2(f,dest/f.name)
            (dest/'exit.json').write_text(json.dumps({'exit_code':None if result is None else result.returncode}),encoding='utf-8')
        launchlogs=list((root/'diagnostics').glob('*/launcher.log'))
        if result.returncode or len(launchlogs)!=1 or 'PLAYER_SELFTEST_OK' not in launchlogs[0].read_text(encoding='utf-8'):
            raise RuntimeError('Le vrai EXE joueur a echoue : voir publication_logs/player_selftest (code '+str(result.returncode)+').')

def prepare_play_test(path,romdir):
    verify_zip(path)
    root=ROOT.parent/'test_joueur_v100';root.mkdir(exist_ok=True)
    dest=Path(tempfile.mkdtemp(prefix='test-',dir=root))
    with zipfile.ZipFile(path) as z:z.extractall(dest)
    game=next(dest.iterdir());shutil.copy2(romdir/'rungun.zip',game/'roms'/'rungun.zip')
    print('Test joueur : '+str(game),flush=True)
    env={k:v for k,v in os.environ.items() if not k.upper().startswith(('PYTHON','RUNGUN_'))}
    win=Path(os.environ['SystemRoot']);env['PATH']=str(win/'System32')+os.pathsep+str(win)
    proc=subprocess.run([str(game/'RunAndGun.exe')],cwd=game,env=env,creationflags=subprocess.CREATE_NO_WINDOW)
    logcopy=ROOT.parent/'publication_logs'/'test_joueur'/dest.name;logcopy.mkdir(parents=True,exist_ok=True)
    for f in (game/'diagnostics').rglob('*'):
        if f.is_file() and f.suffix in ('.log','.zip'):shutil.copy2(f,logcopy/f.name)
    if proc.returncode:raise RuntimeError('Le jeu a retourne '+str(proc.returncode)+' ; diagnostics : '+str(game/'diagnostics'))
    return 0

def readme(r):
    lines='\n'.join(f'{name:<19} CRC32 {info["crc32"]}  {info["bytes"]} bytes' for name,info in sorted(r.items()))
    return f'''RUN AND GUN RECOMP - V0.0.104 PUBLICATION CANDIDATE
Recompiled by LoVeMaKeRz

FRANCAIS
1. Decompressez TOUT le ZIP dans un dossier accessible en ecriture (pas Program Files).
2. Placez votre archive rungun.zip dans le dossier roms, sans la decompresser.
   Set MAME : Run and Gun (ver EAA 1993 10.8), Europe Version AA.
   Les CRC et SHA-256 sont controles au lancement. Les ensembles merged sont acceptes
   si les 14 fichiers exacts ci-dessous sont presents a la racine du ZIP.
   rungun2.zip et konamigx.zip ne sont pas requis pour ce premier jeu.
   rungun.nv est l'EEPROM usine contenue dans le set, pas un BIOS externe.
3. Double-cliquez sur RunAndGun.exe. Aucun compilateur, Python installe,
   MSYS2, telechargement de shaders ou installation administrateur n'est necessaire.
   Les donnees de jeu sont extraites localement. Un pilote Vulkan a jour est recommande.
4. Echap ou START + SELECT : menu. Fleches/Croix : navigation ; A : valider ; B : retour.
   Souris : survol, clic sur la ligne ou les fleches, clic droit pour revenir.
   Curseur masque pendant le jeu, visible dans le menu.
   Au demarrage, un rappel des commandes apparait pendant 5 secondes.
   Manettes Xbox et DualShock 4 via SDL2 (XInput en secours) ;
   clavier fleches, Z/X/C, 5 = credit, Entree = Start.
   Menu Controles : selection du peripherique, configuration clavier et manette.
   Tampon audio Normal (defaut), Faible ou Stable.
   Les quatre presets sont disponibles, le defaut est 16:9 Original style (EasyMode 70%).
   Graphismes : VSync Vulkan Auto/Activee/Desactivee ; resolution shader multipasse Native/1080p/720p.
   La limite de sortie peut modifier le masque CRT ; elle ne change pas la resolution interne.
5. En cas de ralentissements, lancer Diagnostic_Performance.exe. Les neuf tests
   automatiques (dont deux matchs x3) ne modifient pas les sauvegardes. Envoyer le ZIP du dossier diagnostics.
   Toutes les sauvegardes sont dans saves ; diagnostics dans diagnostics.
   Conservez saves lors d'une mise a jour. Ne distribuez pas les dossiers roms,
   saves ni les donnees extraites dans app/engine.

ENGLISH
1. Extract the ENTIRE ZIP to a writable folder (not Program Files).
2. Put your own rungun.zip in roms, without extracting it.
   MAME set: Run and Gun (ver EAA 1993 10.8), Europe Version AA.
   Merged sets work if all 14 required files below are present at ZIP root.
   No rungun2.zip or konamigx.zip required. Factory EEPROM is rungun.nv in the set.
3. Double-click RunAndGun.exe. No game compilation, compiler, Python installation,
   MSYS2, shader download or administrator installation is required.
   ROM assets are extracted locally. An up-to-date Vulkan driver is recommended.
4. Escape or START + SELECT opens the menu. D-pad/arrows, A select, B back.
   Mouse: hover, click a row or arrows, right-click to go back.
   Cursor hidden during gameplay and visible in the menu.
   A five-second control reminder appears on startup.
   Xbox / DualShock 4 controllers via SDL2 (XInput fallback), or arrows,
   Z/X/C, 5 = credit, Enter = Start. Controls menu: select device and remap keys/buttons.
   Audio buffer: Normal (default), Low, Stable.
   Default preset: 16:9 Original style (EasyMode 70%).
   Graphics: Vulkan VSync Auto/On/Off; multipass shader output Native/1080p/720p.
   Capped output can change CRT mask appearance; internal resolution is unchanged.
5. For performance issues, run Diagnostic_Performance.exe. Nine automatic tests (including two x3 matches)
   leave saves untouched. Send the ZIP from diagnostics.
   Saves and diagnostics remain in saves and diagnostics. Keep saves for updates.
   Do not redistribute roms, saves or the extracted files in app/engine.

LINUX / STEAM DECK (experimental, NOT validated)
In Desktop Mode, open Steam > Add a Game > Add a Non-Steam Game > Browse.
Select RunAndGun.exe, open its Properties > Compatibility, and force Proton.
Set Start In to the extracted game folder if needed. Then press Play.
No native Linux version is supplied; compatibility, controller and Vulkan need testing.

REQUIRED ROM MEMBERS
{lines}

Unofficial fan project, not affiliated with Konami. No original ROM files are supplied.
The executable includes static translations of game code; the right to redistribute
that executable and each third-party shader/license must be checked before public release.
See THIRD_PARTY.txt. Driver shader pipeline compilation may occur on first use;
this is not game compilation and requires no tools from the player.
'''

def package(cc,romdir,out):
    if os.name!='nt':raise RuntimeError('Outil de publication Windows x64 uniquement')
    logs=ROOT.parent/'publication_logs';logs.mkdir(exist_ok=True)
    print('1/7 - Verification des ROM et installation des 16 shaders',flush=True)
    report,archives=audit.read_archives(romdir)
    with cat.exclusive(cat.CACHE):
        reuse(ROOT,romdir,PY_SHA)
        cat.install_runtime(cat.CACHE)
        for mode in cat.PRESETS:cat.install_preset(cat.CACHE,mode)
    cache=slang.cache_sources(ROOT/'shader_sources_v073',legacy=ROOT/'shader_sources_v072',log=logs/'slang_preflight.log')
    if set(cache)!=set(slang.SOURCES):raise RuntimeError('Un shader classique manque : voir slang_preflight.log')
    print('2/7 - Compilation du moteur Windows et test de 120 images',flush=True)
    folder,_=base.build(romdir,cc,ROOT/'publication_build_v098',logs)
    original=json.loads((folder/'manifest_v098.json').read_text(encoding='utf-8'))
    # Verify embedded mask, not just availability of source files.
    header=(folder/'crt_spirv_v075.h').read_text(encoding='ascii')
    if not original.get('multipass_host') or f'#define RG_SLANG_MASK {sum(slang.SHADER_BITS.values())}\n' not in header:raise RuntimeError('Moteur incomplet : publication refusee (shader de secours ou multipasse absent)')
    print('3/7 - Audit CPU obligatoire : 5 parcours dont 2 longs, replays et BIOS sur EEPROM isolee',flush=True)
    audit_logs=Path(tempfile.mkdtemp(prefix='audit_v100_',dir=logs))
    verified=verify_cpu(folder,audit_logs)
    if not verified['ok'] or verified['engine_sha256']!=original['outputs']['RunAndGun.exe']:raise RuntimeError('Audit CPU non valide pour cet executable.')
    print('4/7 - Assemblage du jeu portable, sans ROM ni compilation utilisateur',flush=True)
    out.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='release-',dir=out) as tmp:
        release=Path(tmp)/'RunAndGun_Recomp_V104_Windows_x64';app=release/'app';engine=app/'engine';engine.mkdir(parents=True)
        shutil.copy2(folder/'RunAndGun.exe',engine/'RunAndGun.exe')
        if sha((engine/'RunAndGun.exe').read_bytes())!=verified['engine_sha256']:raise RuntimeError('Le moteur copie ne correspond pas au moteur audite.')
        install_sdl(ROOT/'publication_cache_v090',engine)
        r=archives['rungun.zip'];roms=rom_manifest(r);assets=make_assets(r)
        expected={n:sha(b) for n,b in assets.items()}
        if any(expected[n]!=original['outputs'][n] for n in ASSETS):raise RuntimeError('Assets runtime differents de la compilation')
        (engine/'release_manifest.json').write_text(json.dumps({'rom_files':roms,'asset_hashes':expected,'engine_sha256':original['outputs']['RunAndGun.exe']},indent=2),encoding='utf-8')
        (engine/'manifest_v098.json').write_text(json.dumps({'multipass_host':True}),encoding='utf-8')
        for name in MODULES:shutil.copy2(ROOT/name,app/name)
        # Suppress the console of the engine when launched by pythonw.
        p=app/'lancer_pc_v098.py';text=p.read_text(encoding='utf-8');needle='timeout=90 if smoke else None)'
        if text.count(needle)!=1:raise RuntimeError('V098 run_game call changed')
        p.write_text(text.replace(needle,'timeout=90 if smoke else None,creationflags=subprocess.CREATE_NO_WINDOW if os.name=="nt" else 0)'),encoding='utf-8')
        copy_catalog(app/'shaders_v084')
        bundled_python(app/'python',ROOT/'publication_cache_v090')
        base.command([cc,'-O2','-Wall','-Wextra','-municode','-mwindows','-static-libgcc',ROOT/'launch_gui_v100.c','-o',release/'RunAndGun.exe','-luser32'],logs/'compilation_launcher.log',cwd=ROOT)
        base.command([cc,'-O2','-Wall','-Wextra','-municode','-mwindows','-static-libgcc','-DRG_BENCHMARK_LAUNCHER',ROOT/'launch_gui_v100.c','-o',release/'Diagnostic_Performance.exe','-luser32'],logs/'compilation_benchmark.log',cwd=ROOT)
        add_dependencies(cc,[release/'RunAndGun.exe',release/'Diagnostic_Performance.exe',engine/'RunAndGun.exe',engine/'SDL2.dll',app/'shaders_v084'/'runtime'/'librashader.dll'],app/'python',logs)
        # Keep licenses and the exact shader source used in the binary.
        third=release/'third_party';third.mkdir();shutil.copy2(ROOT/'LICENSE_REFERENCE.txt',third/'MAME_REFERENCE.txt')
        single=third/'single_pass_sources';single.mkdir()
        for tag,name in slang.SOURCES.items():(single/name).write_bytes(cache[tag])
        for name in ('crt_adapted.comp','crt.spv'):
            shutil.copy2(folder/name,single/name)
        for name in ('slang_v072.py','slang_v073.py','crt_vulkan_v075.comp'):shutil.copy2(ROOT/name,single/name)
        (release/'THIRD_PARTY.txt').write_text('''SDL2 2.32.10, zlib license: app/engine/SDL2_LICENSE.txt; https://github.com/libsdl-org/SDL/releases/tag/release-2.32.10.
MAME hardware references: third_party/MAME_REFERENCE.txt.
Python runtime: app/python/LICENSE.txt, https://www.python.org/downloads/release/python-3149/.
Libretro shader sources and individual author notices: third_party/single_pass_sources and app/shaders_v084/upstream.
https://github.com/libretro/slang-shaders ; exact multipass commits in installed/*.json.
librashader 0.11.2 (MPL-2.0): source at https://github.com/SnowflakePowered/librashader/tree/librashader-v0.11.2 ; retained runtime notices in app/shaders_v084/runtime.
Redistribution review required: check all shader licenses and obligations (including source availability), and rights to the translated game code. This is a candidate, not a legal clearance.
''',encoding='utf-8')
        (release/'LISEZ_MOI_README.txt').write_text(readme(roms),encoding='utf-8-sig')
        for name in ('roms','saves','diagnostics'):
            d=release/name;d.mkdir();(d/'LISEZ_MOI.txt').write_text('Local folder / Dossier local. See LISEZ_MOI_README.txt.\n',encoding='utf-8')
        print('5/7 - Verification locale avec le Python embarque et le moteur compile',flush=True)
        # Exercise the bundled interpreter and asset loader using a private staging ROM only.
        smoke_code='import sys;from pathlib import Path;sys.path.insert(0,str(Path(sys.argv[1])));import json,release_assets_v090 as a,lancer_pc_v098; m=json.loads(Path(sys.argv[2]).read_text());a.prepare(Path(sys.argv[3]),Path(sys.argv[4]),m);print("ASSETS OK")'
        private=Path(tmp)/'private_test';private.mkdir()
        base.command([app/'python'/'python.exe','-B','-c',smoke_code,app,engine/'release_manifest.json',romdir/'rungun.zip',private],logs/'embedded_python_test.log',cwd=release)
        if any(sha((private/n).read_bytes())!=expected[n] for n in ASSETS):raise RuntimeError('Test ROM runtime echoue')
        shutil.rmtree(private)
        print('6/7 - Creation du ZIP utilisateur',flush=True)
        final=out/f'RunAndGun_Recomp_V0.0.104_Windows_x64_CANDIDATE_{time.strftime("%Y%m%d_%H%M%S")}.zip'
        partial=final.with_suffix('.partial')
        try:
            with zipfile.ZipFile(partial,'w',zipfile.ZIP_DEFLATED,compresslevel=5) as z:
                for p in sorted(release.rglob('*')):
                    if p.is_file():z.write(p,p.relative_to(release.parent).as_posix())
            verify_zip(partial)
            print('7/7 - Test du vrai EXE joueur (fenetres Vulkan EasyMode et Guest Advanced HD)',flush=True)
            test_archive(partial,romdir,logs)
            os.replace(partial,final)
        finally:partial.unlink(missing_ok=True)
        (final.with_suffix('.sha256.txt')).write_text(sha(final.read_bytes())+'  '+final.name+'\n',encoding='ascii')
        print('ZIP cree : '+str(final),flush=True)
        return final

def main():
    p=argparse.ArgumentParser();p.add_argument('--cc');p.add_argument('--play-test',type=Path);p.add_argument('--roms',type=Path,default=ROOT.parent/'roms');p.add_argument('--out',type=Path,default=ROOT.parent/'PUBLICATION');a=p.parse_args()
    try:
        if a.play_test:return prepare_play_test(a.play_test.resolve(),a.roms.resolve())
        if not a.cc:p.error('--cc required')
        package(a.cc,a.roms.resolve(),a.out.resolve());return 0
    except Exception:
        import traceback;traceback.print_exc();return 1
if __name__=='__main__':sys.exit(main())
