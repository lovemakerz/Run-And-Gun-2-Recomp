"""Portable windowed player, including the same launch path in publication self-test."""
import ctypes,datetime,json,os,sys,traceback,zipfile,subprocess,re,platform,shutil,tempfile,time
from pathlib import Path
ROOT=Path(__file__).resolve().parent.parent
SELF_TEST=sys.argv[1:]==['--self-test']
BENCHMARK=sys.argv[1:]==['--benchmark']

def message(fr,en,flags=0x40):
    if SELF_TEST:return 0
    french=(ctypes.windll.kernel32.GetUserDefaultUILanguage()&0x3ff)==0x0c
    return ctypes.windll.user32.MessageBoxW(None,fr if french else en,'Run and Gun Recomp',flags|0x10000)

def validation(engine,host,logdir):
    """No compilation, exercise the packaged engine and both Vulkan paths."""
    import catalogue_v087 as cat
    if set(cat.installed())!=set(cat.PRESETS):raise RuntimeError('Catalogue incomplet / incomplete shader catalogue')
    host.run_game(engine,logdir/'selftest_headless.log',smoke=True)
    advanced=cat.runtime_environment()
    if not advanced:raise RuntimeError('Multipass runtime unavailable')
    # Verify actual graphical execution; do not allow silent fallback.
    for mode in (3,14):
        frames=420 if mode==3 else 120
        env={k:v for k,v in os.environ.items() if not k.upper().startswith('RUNGUN_')}
        env.update(advanced)
        env.update(RUNGUN_PCM_ADVANCE='1',RUNGUN_LIVE='window',RUNGUN_AUDIO_LIVE='0',RUNGUN_REVERB='1',RUNGUN_WIDE='1',RUNGUN_FULLSCREEN='0',RUNGUN_CRT=str(mode),RUNGUN_CRT_STRENGTH='70' if mode==3 else '100',RUNGUN_RESOLUTION='1' if mode==3 else '3',RUNGUN_CRT_GRID='0',RUNGUN_LIVE_LIMIT=str(frames),RUNGUN_LIVE_SAMPLE='1',RUNGUN_GFX_TERRAIN='terrain.bin',RUNGUN_GFX_SPRITES='sprites.bin',RUNGUN_GFX_TEXT='text.bin')
        stem=f'selftest_shader_{mode}';a=logdir/(stem+'.log');b=logdir/(stem+'_hote.log')
        with a.open('wb') as stdout,b.open('wb') as stderr:
            proc=subprocess.run([str(engine/'RunAndGun.exe'),*host.ARGS],cwd=engine,env=env,stdout=stdout,stderr=stderr,creationflags=subprocess.CREATE_NO_WINDOW,timeout=120)
        trace=b.read_text(encoding='utf-8',errors='replace')
        guest=a.read_text(encoding='utf-8',errors='replace')
        if proc.returncode or re.search(r'^(?:STOP PC=|Z80_STOP\b)',guest,re.M) or not re.search(rf'^LIVE END frame={frames} rendered={frames}\s*$',guest,re.M):raise RuntimeError(f'Shader {mode}: engine test failed ({proc.returncode})')
        if not re.search(r'LIVE_VULKAN_GPU .* slang=31\b',trace) or 'LIVE_VULKAN presentation failed' in trace or 'LIVE_VULKAN unavailable' in trace:raise RuntimeError(f'Shader {mode}: Vulkan fallback')
        if 'LIVE_SDL controller subsystem ready' not in trace:raise RuntimeError('SDL2 controller initialization failed')
        if mode==3 and ('LIVE_STARTUP_HINT begin' not in trace or 'LIVE_STARTUP_HINT end' not in trace):raise RuntimeError('Startup reminder timing test failed')
        if mode==14 and ('LIVE_MULTIPASS_READY' not in trace or 'LIVE_MULTIPASS_FALLBACK' in trace):raise RuntimeError('Guest Advanced HD: multipass failed')
        if mode==14 and ('LIVE_VULKAN_OVERLAP enabled=1' not in trace or not re.search(r'LIVE_VULKAN_OVERLAP frames=\d+ cpu_gap_ms=',trace)):raise RuntimeError('Guest Advanced HD: GPU overlap not exercised')
    print('PLAYER_SELFTEST_OK',flush=True)

BENCHMARK_MATCH_INPUTS='277 284 1 16\n297 305 1 16\n351 359 4 1\n365 373 4 1\n431 438 1 32\n444 448 1 32\n475 480 4 1\n488 491 4 1\n497 504 4 1\n728 733 4 1\n738 744 4 1\n748 752 4 1\n757 761 4 1\n767 773 4 1\n778 786 1 128\n805 815 1 128\n824 831 1 64\n839 845 1 16\n852 860 1 16\n867 878 1 16\n885 894 1 16\n900 910 1 16\n922 931 1 128\n940 946 1 128\n976 980 1 8\n988 993 1 8\n999 1004 1 8\n1009 1014 1 8\n1022 1027 1 8\n1033 1041 1 8\n1068 1076 1 16\n1083 1090 1 16\n1096 1103 1 16\n1109 1116 1 16\n1121 1128 1 16\n1133 1142 1 16\n1150 1159 1 16\n1166 1174 1 16\n1180 1190 1 16\n1195 1204 1 16\n1228 1251 1 16\n1258 1280 1 16\n1288 1303 1 32\n1308 1319 1 16\n1330 1366 1 128\n1373 1381 1 128\n1397 1409 1 16\n1448 1449 1 128\n1497 1504 1 128\n1515 1524 4 1\n1544 1557 1 16\n1570 1575 4 1\n1580 1585 4 1\n1589 1595 4 1\n1604 1623 1 128\n1635 1691 1 16\n1697 1707 1 16\n1714 1730 1 16\n1736 1753 1 16\n1759 1770 1 16\n1779 1794 1 16\n1800 1825 1 16\n1875 1885 1 16\n2068 2074 1 16\n2148 2158 1 16\n2194 2207 1 8\n2207 2209 1 72\n2209 2214 1 73\n2214 2232 1 9\n2232 2237 1 41\n2237 2241 1 33\n2241 2247 1 1\n2249 2258 1 1\n2258 2268 1 9\n2268 2277 1 8\n2277 2278 1 10\n2278 2280 1 8\n2280 2285 1 10\n2285 2294 1 74\n2294 2315 1 10\n2315 2332 1 8\n2332 2334 1 72\n2334 2342 1 74\n2342 2361 1 10\n2361 2362 1 24\n2362 2375 1 16\n2383 2387 1 16\n2387 2403 1 18\n2403 2406 1 2\n2406 2414 1 10\n2414 2419 1 2\n2419 2427 1 4\n2427 2430 1 36\n2430 2435 1 38\n2435 2462 1 6\n2462 2480 1 4\n2480 2493 1 5\n2493 2508 1 4\n2508 2520 1 5\n2520 2530 1 4\n2530 2545 1 5\n2545 2553 1 1\n2553 2558 1 9\n2558 2562 1 8\n2562 2573 1 10\n2573 2586 1 2\n2586 2595 1 34\n2595 2617 1 2\n2617 2622 1 6\n2622 2652 1 4\n2652 2658 1 5\n2658 2662 1 4\n2662 2676 1 6\n2676 2709 1 4\n2709 2780 1 5\n2780 2788 1 1\n2788 2789 1 65\n2789 2815 1 73\n2815 2834 1 65\n2834 2840 1 1\n2840 2843 1 5\n2843 2846 1 4\n2846 2850 1 6\n2850 2935 1 22\n2935 2937 1 6\n2952 2968 1 16\n2985 2995 1 16\n3003 3012 1 32\n3023 3026 1 2\n3026 3031 1 10\n3031 3041 1 8\n3041 3060 1 10\n3060 3063 1 8\n3063 3075 1 9\n3075 3097 1 41\n3097 3121 1 9\n3121 3126 1 1\n3126 3138 1 9\n3138 3144 1 1\n3144 3147 1 5\n3147 3174 1 4\n3174 3175 1 5\n3175 3178 1 4\n3180 3186 1 2\n3186 3203 1 10\n3203 3206 1 26\n3206 3215 1 18\n3215 3233 1 22\n3233 3242 1 6\n3242 3268 1 2\n3293 3307 1 2\n3320 3330 1 16\n3342 3345 1 16\n3345 3352 1 18\n3352 3363 1 2\n3363 3377 1 6\n3377 3402 1 4\n3402 3413 1 6\n3413 3414 1 38\n3414 3419 1 36\n3419 3421 1 38\n3421 3429 1 6\n3429 3438 1 70\n3438 3447 1 6\n3447 3453 1 4\n3453 3454 1 6\n3454 3457 1 70\n3457 3463 1 66\n3463 3477 1 2\n3478 3479 1 4\n3479 3480 1 5\n3480 3488 1 1\n3488 3500 1 9\n3500 3506 1 1\n3506 3516 1 5\n3516 3531 1 37\n3531 3537 1 5\n3537 3540 1 4\n3541 3546 1 2\n3546 3548 1 34\n3548 3550 1 32\n3550 3560 1 36\n3560 3565 1 4\n3565 3571 1 5\n3571 3572 1 1\n3575 3582 1 10\n3582 3590 1 74\n3590 3600 1 10\n'

def performance_benchmark(engine,host,logdir):
    """Seven boot/title sequences and two scripted x3 match comparisons; isolated saves."""
    import catalogue_v087 as cat
    if message('Neuf tests automatiques vont se lancer, dont deux matchs x3. Ne touche pas aux commandes et laisse les fenetres se fermer seules. Aucun reglage ni sauvegarde ne sera modifie.\n\nOK : demarrer. Annuler : quitter.', 'Nine automatic tests will run, including two x3 matches. Do not touch the controls and let the windows close automatically. No settings or saves will be changed.\n\nOK: start. Cancel: exit.',0x31)!=1:return
    rows=[]
    cases=(('cpu_headless',None,0,0),('no_crt',0,0,0),('easymode',3,0,0),('guest_hd',14,0,0),('guest_hd_1080',14,1,0),('guest_hd_720',14,2,0),('guest_hd_no_vsync',14,0,2),('guest_hd_match_sync',14,0,0),('guest_hd_match_overlap',14,0,0))
    # Absolute installed shader paths, independent from saved recovery preferences.
    advanced=cat.runtime_environment()
    from release_assets_v090 import ASSETS
    with tempfile.TemporaryDirectory(prefix='benchmark-',dir=logdir) as tmp:
        private=Path(tmp)
        for name in ('RunAndGun.exe',*ASSETS):shutil.copy2(engine/name,private/name)
        for dll in engine.glob('*.dll'):shutil.copy2(dll,private/dll.name)
        for name,mode,cap,vsync in cases:
            shutil.copy2(engine/'eeprom.bin',private/'eeprom.bin')
            match=name.startswith('guest_hd_match_')
            frames=3600 if match else 900
            env={k:v for k,v in os.environ.items() if not k.upper().startswith('RUNGUN_')}
            if mode==14:env.update(advanced)
            env.update(RUNGUN_PCM_ADVANCE='1',RUNGUN_LIVE='headless' if mode is None else 'window',RUNGUN_AUDIO_LIVE='0' if mode is None else '1',RUNGUN_REVERB='1',RUNGUN_WIDE='1',RUNGUN_FULLSCREEN='1',RUNGUN_CRT=str(mode or 0),RUNGUN_CRT_STRENGTH='100' if mode==14 else '70',RUNGUN_RESOLUTION='1',RUNGUN_CRT_GRID='0',RUNGUN_LIVE_LIMIT=str(frames),RUNGUN_LIVE_SAMPLE='1',RUNGUN_GFX_TERRAIN='terrain.bin',RUNGUN_GFX_SPRITES='sprites.bin',RUNGUN_GFX_TEXT='text.bin')
            env.update(RUNGUN_MP_CAP=str(cap),RUNGUN_VSYNC=str(vsync),RUNGUN_SYNC_GPU='1' if name.endswith('_sync') else '0')
            if match:
                (private/'benchmark_match.txt').write_text(BENCHMARK_MATCH_INPUTS,encoding='ascii')
                env.update(RUNGUN_LIVE='window_script',RUNGUN_LIVE_SCRIPT='benchmark_match.txt',RUNGUN_RESOLUTION='3')
            a=logdir/(name+'.log');b=logdir/(name+'_hote.log');start=time.perf_counter();code=None;error=None
            try:
                with a.open('wb') as stdout,b.open('wb') as stderr:
                    result=subprocess.run([str(private/'RunAndGun.exe'),*host.ARGS],cwd=private,env=env,stdout=stdout,stderr=stderr,creationflags=subprocess.CREATE_NO_WINDOW,timeout=300 if match else 180)
                    code=result.returncode
            except (OSError,subprocess.TimeoutExpired) as exc:error=str(exc)
            seconds=time.perf_counter()-start
            guest=a.read_text(encoding='utf-8',errors='replace') if a.exists() else ''
            trace=b.read_text(encoding='utf-8',errors='replace') if b.exists() else ''
            complete=bool(re.search(rf'^LIVE END frame={frames} rendered={frames}\s*$',guest,re.M))
            cpu_stop=bool(re.search(r'^(?:STOP PC=|Z80_STOP\b)',guest+'\n'+trace,re.M))
            fallback=(mode in (3,14) and ('LIVE_VULKAN_GPU ' not in trace or 'LIVE_VULKAN presentation failed' in trace or 'LIVE_VULKAN unavailable' in trace or (mode==14 and ('LIVE_MULTIPASS_READY' not in trace or 'LIVE_MULTIPASS_FALLBACK' in trace))))
            row={'case':name,'requested_cap':cap,'requested_vsync':vsync,'requested_frames':frames,'requested_scale':3 if match else 1,'sync_gpu':name.endswith('_sync'),'match_reached':bool(re.search(r'^LIVE_SCENE frame=\d+ scene=02/05/',trace,re.M)) if match else None,'x3_reached':bool(re.search(r'^LIVE_INTERNAL_RES frame=\d+ scale=3\b',trace,re.M)) if match else None,'complete':complete,'exit_code':code,'seconds':round(seconds,3),'wall_fps':round(frames/seconds,2) if complete and seconds>0 else None,'cpu_stop':cpu_stop,'shader_fallback':bool(fallback),'error':error,'performance_lines':[line for line in trace.splitlines() if line.startswith(('LIVE_PERF ','LIVE_SCALE_PERF ','LIVE_FRAME_TIMING ','LIVE_VULKAN_TIMING ','LIVE_VULKAN_OVERLAP ','LIVE_VULKAN_GPU ','LIVE_VULKAN_ADAPTER ','LIVE_VULKAN_SWAPCHAIN ','LIVE_MULTIPASS_RESULT ','LIVE_MULTIPASS_SIZE ','LIVE_MULTIPASS_BLIT ','LIVE_AUDIO_UNDERRUNS ','LIVE_AUDIO_RESULT '))]}
            rows.append(row)
            (logdir/'benchmark.json').write_text(json.dumps({'version':'0.0.104','cases':rows},indent=2),encoding='utf-8')
    message('Diagnostic termine. Envoie le ZIP RAPPORT_RUNANDGUN_V104 qui sera cree dans le dossier diagnostics apres cette fenetre.','Benchmark finished. Send the RAPPORT_RUNANDGUN_V104 ZIP created in the diagnostics folder after this window closes.')
    os.startfile(str(ROOT/'diagnostics'))

def main():
    stamp=datetime.datetime.now().strftime('%Y%m%d_%H%M%S_%f')
    logdir=ROOT/'diagnostics'/stamp
    logdir.mkdir(parents=True,exist_ok=True)
    with (logdir/'launcher.log').open('w',encoding='utf-8',buffering=1) as stream:
        sys.stdout=sys.stderr=stream
        try:
            print('PLAYER V104 bootstrap',flush=True)
            print('Python:',sys.version,'Root:',ROOT,flush=True)
            info={'os':platform.platform(),'architecture':platform.machine(),'processor':os.environ.get('PROCESSOR_IDENTIFIER') or platform.processor(),'logical_cpus':os.cpu_count()}
            try:
                info.update(screen_width=ctypes.windll.user32.GetSystemMetrics(0),screen_height=ctypes.windll.user32.GetSystemMetrics(1))
            except Exception:pass
            (logdir/'system.json').write_text(json.dumps(info,ensure_ascii=False,indent=2),encoding='utf-8')
            # Imports belong inside the logged exception handler (pythonw has no console).
            from portable_v078 import exclusive
            from release_assets_v090 import prepare,sha
            import lancer_pc_v098 as host
            host.ROOT=ROOT
            print('Imports OK',flush=True)
            with exclusive(ROOT/'saves'):
                rom=ROOT/'roms'/'rungun.zip'
                while not rom.is_file():
                    if SELF_TEST:raise FileNotFoundError(rom)
                    if message('Place rungun.zip (Europe AA, 1993 10.8) dans le dossier roms. OK ouvre le dossier ; Annuler quitte.','Place rungun.zip (Europe AA, 1993 10.8) in the roms folder. OK opens it; Cancel quits.',0x31)!=1:return 0
                    rom.parent.mkdir(exist_ok=True);os.startfile(str(rom.parent))
                    if message('Une fois le ZIP copié, clique sur Réessayer.','Once the ZIP is copied, click Retry.',0x35)!=4:return 0
                app=ROOT/'app';engine=app/'engine'
                manifest=json.loads((engine/'release_manifest.json').read_text(encoding='utf-8'))
                if sha((engine/'RunAndGun.exe').read_bytes())!=manifest['engine_sha256']:raise ValueError('Engine integrity error / moteur endommage')
                prepare(rom,engine,manifest)
                print('ROM assets OK',flush=True)
                if SELF_TEST:validation(engine,host,logdir)
                elif BENCHMARK:performance_benchmark(engine,host,logdir)
                else:host.run_game(engine,logdir/'jeu.log',menu_default=True)
            return 0
        except Exception as exc:
            traceback.print_exc(file=stream);stream.flush()
            message('Impossible de lancer le jeu.\n\n'+str(exc)+'\n\nLes sauvegardes sont conservées. Consulte le dossier diagnostics.','Unable to launch the game.\n\n'+str(exc)+'\n\nSaves are preserved. See the diagnostics folder.',0x10)
            return 1 if SELF_TEST else 101
        finally:
            try:
                stream.flush()
                with zipfile.ZipFile(ROOT/'diagnostics'/('RAPPORT_RUNANDGUN_V104_'+stamp+'.zip'),'w',zipfile.ZIP_DEFLATED) as z:
                    for p in logdir.iterdir():
                        if p.is_file() and p.suffix.lower() in ('.log','.json','.txt','.csv','.ppm','.rgv','.rgc'):z.write(p,p.name)
            except OSError:pass
if __name__=='__main__':
    try:sys.exit(main())
    except Exception as e:
        message('Impossible de démarrer. Vérifie que le dossier du jeu est accessible en écriture.\n'+str(e),'Unable to start. Make sure the game folder is writable.\n'+str(e),0x10)
        sys.exit(1 if SELF_TEST else 101)
