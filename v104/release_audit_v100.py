"""Creator-side mandatory CPU regression gate. Never reads the player's saves.
Tests the exact executable built for release with the original factory EEPROM.
No claim of exhaustive CPU coverage; scripted inputs are ordinary active-low ports.
"""
import concurrent.futures, hashlib, json, os, re, shutil, subprocess, tempfile, time
from pathlib import Path
from verifier_bios_v081 import verify as verify_bios
ROOT=Path(__file__).resolve().parent
FIXTURE=ROOT/'tests'/'fixtures'/'match_v097_inputs.txt'
ASSETS=('main_image.bin','z80_rom.bin','samples.bin','terrain.bin','sprites.bin','text.bin','eeprom.bin')
ARGS=('main_image.bin','eeprom.bin','z80_rom.bin','samples.bin','palette.ppm','video_state.bin','video_checkpoint.bin','video_intro.bin')

def sha(path):
    with Path(path).open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def scenarios():
    original=FIXTURE.read_text(encoding='ascii')
    prefix=[]
    for line in original.splitlines():
        start,end,port,mask=map(int,line.split())
        if start<2160:prefix.append(f'{start} {min(end,2160)} {port} {mask}')
    # Keep the known match entry sequence, vary the actual game commands thereafter.
    # No forced guest memory/state changes, no synthetic success markers.
    def variant(pattern,limit):
        lines=list(prefix)
        for i,start in enumerate(range(2160,limit,90)):
            direction,action=pattern[i%len(pattern)]
            lines.append(f'{start} {min(start+55,limit)} 1 {direction}')
            lines.append(f'{start+25} {min(start+36,limit)} 1 {action}')
        return '\n'.join(lines)+'\n'
    # Long paths: same genuine startup sequence, six different action/direction
    # pairs; the continuation variant inserts coin/start/button pulses. No state
    # writes, forced scores or altered clock. Both run for ten simulated minutes.
    def endurance(continue_play):
        limit=36000
        lines=list(prefix)
        pattern=[(1,16),(4,32),(2,64),(8,16),(5,32),(10,64)]
        for i,start in enumerate(range(2160,limit,120)):
            direction,action=pattern[i%len(pattern)]
            lines.extend([f'{start} {start+60} 1 {direction}',f'{start+25} {start+35} 1 {action}'])
        if continue_play:
            for t in range(9600,limit,240):
                lines.extend([f'{t} {t+8} 4 1',f'{t+30} {t+42} 1 128',f'{t+60} {t+72} 1 16'])
        return '\n'.join(lines)+'\n'
    return [('replay_v096',original,9240,1,1,True),
            ('variant_4_3',variant([(1,16),(4,32),(2,64),(8,16)],5040),5040,0,1,False),
            ('variant_hd',variant([(5,64),(10,32),(6,16),(9,64)],5040),5040,1,3,False),
            ('long_match',endurance(False),36000,1,1,False),
            ('long_continue',endurance(True),36000,1,3,False)]

def ordered_stages(scenes,stages):
    """Require observed transitions in order, not merely a frame count."""
    pending=iter(stages);want=next(pending,None)
    for frame,mode,stage,sub,active in scenes:
        if mode=='02' and stage==want:
            want=next(pending,None)
            if want is None:return True
    return want is None

def assess(code,guest,host,limit,sample,wide,scale,require_replay,name=None):
    scenes=re.findall(r'^LIVE_SCENE frame=(\d+) scene=([0-9a-f]{2})/([0-9a-f]{2})/([0-9a-f]{2}) mode=\d+ active=([01])',host,re.M)
    scenes=[scene for scene in scenes if 0<int(scene[0])<=limit]
    expected=limit//sample
    checks={
        'exit_normal':code==0,
        'exact_end':bool(re.search(rf'^LIVE END frame={limit} rendered={expected}\s*$',guest,re.M)),
        'no_cpu_stop':not re.search(r'^(?:STOP PC=|Z80_STOP\b)',guest+'\n'+host,re.M),
        'no_render_failure':not re.search(r'^LIVE (?:wide )?render failed',host,re.M),
        'match_reached':any(m=='02' and stage=='05' for _,m,stage,_,_ in scenes),
        'aspect_verified':any(m=='02' and stage=='05' and active==str(wide) for _,m,stage,_,active in scenes),
        'resolution_verified':bool(re.search(rf'^LIVE_INTERNAL_RES frame=\d+ scale={scale}\b',host,re.M)),
        'eeprom_clean':'EEPROM_SAVE_FAILED' not in host and bool(re.search(r'^EEPROM_RESULT .* invalid=0\b',host,re.M)),
    }
    if require_replay:checks['replay_reached']=any(m=='02' and stage=='0b' for _,m,stage,_,_ in scenes)
    if name=='long_match':
        checks['period_end_and_selection']=ordered_stages(scenes,('05','0d','0f','00'))
    if name=='long_continue':
        checks['continued_period']=ordered_stages(scenes,('05','0d','06','05','07','03','05','0d','06','05'))
    return checks, scenes

def run_case(folder,logs,scenario,timeout=900):
    name,script,limit,wide,scale,require_replay=scenario
    sample=120
    assert limit%sample==0
    start=time.monotonic();exe=folder/('RunAndGun.exe' if os.name=='nt' else 'RunAndGun')
    guestlog=logs/(name+'.log');hostlog=logs/(name+'_hote.log')
    # Preserve the script itself to make any future failure reproducible.
    (logs/(name+'_inputs.txt')).write_text(script,encoding='ascii')
    code=None;error=None;saved_size=0
    try:
        with tempfile.TemporaryDirectory(prefix='rg100-cpu-',dir=logs) as temp:
            work=Path(temp)
            for n in ASSETS:shutil.copyfile(folder/n,work/n)
            (work/'script.txt').write_text(script,encoding='ascii')
            env={k:v for k,v in os.environ.items() if not k.upper().startswith('RUNGUN_')}
            env.update(RUNGUN_LIVE='script',RUNGUN_LIVE_SCRIPT='script.txt',RUNGUN_LIVE_LIMIT=str(limit),RUNGUN_LIVE_SAMPLE=str(sample),RUNGUN_WIDE=str(wide),RUNGUN_RESOLUTION=str(scale),RUNGUN_PCM_ADVANCE='1',RUNGUN_AUDIO_LIVE='0',RUNGUN_GFX_TERRAIN='terrain.bin',RUNGUN_GFX_SPRITES='sprites.bin',RUNGUN_GFX_TEXT='text.bin',RUNGUN_EEPROM_SAVE='eeprom.bin')
            with guestlog.open('wb') as stdout,hostlog.open('wb') as stderr:
                proc=subprocess.run([str(exe),*ARGS],cwd=work,env=env,stdout=stdout,stderr=stderr,timeout=timeout,**({'creationflags':subprocess.CREATE_NO_WINDOW} if os.name=='nt' else {}))
                code=proc.returncode
            saved_size=(work/'eeprom.bin').stat().st_size
    except (OSError,subprocess.TimeoutExpired) as exc:error=str(exc)
    guest=guestlog.read_text(encoding='utf-8',errors='replace') if guestlog.exists() else ''
    host=hostlog.read_text(encoding='utf-8',errors='replace') if hostlog.exists() else ''
    checks,scenes=assess(code,guest,host,limit,sample,wide,scale,require_replay,name=name)
    checks['test_eeprom_size']=saved_size==128
    checks['no_runner_error']=error is None
    result={'name':name,'requested_frames':limit,'code':code,'seconds':round(time.monotonic()-start,2),'checks':checks,'scenes':scenes,'error':error,'ok':all(checks.values())}
    print(f"CPU {name}: {'OK' if result['ok'] else 'ECHEC'} ({limit} images demandees)",flush=True)
    return result

def verify(folder,logs,workers=2):
    folder=Path(folder).resolve();logs=Path(logs).resolve();logs.mkdir(parents=True,exist_ok=True)
    exe=folder/('RunAndGun.exe' if os.name=='nt' else 'RunAndGun')
    hashes={n:sha(folder/n) for n in (*ASSETS,exe.name)}
    report={'version':'0.0.100','engine_sha256':hashes[exe.name],'complete_cpu_coverage':False,'gameplay':[],'bios':None,'ok':False}
    try:
        with concurrent.futures.ThreadPoolExecutor(max_workers=max(1,min(2,workers))) as pool:
            report['gameplay']=list(pool.map(lambda s:run_case(folder,logs,s),scenarios()))
        if len(report['gameplay'])!=len(scenarios()) or not all(r['ok'] for r in report['gameplay']):raise RuntimeError('Audit match incomplet : voir cpu_audit.json et les traces.')
        # The existing BIOS suite checks actual states, ROM sums and EEPROM reload.
        report['bios']=verify_bios(folder,logs/'bios',workers=workers)
        if report['bios'].get('passed')!=11 or report['bios'].get('total')!=11 or len(report['bios'].get('results',[]))!=11 or not all(r.get('ok') for r in report['bios']['results']):raise RuntimeError('Audit BIOS incomplet.')
        report['unchanged_inputs']=all(sha(folder/n)==v for n,v in hashes.items())
        if not report['unchanged_inputs']:raise RuntimeError('Les fichiers source du test ont change.')
        report['ok']=True
        return report
    except Exception as exc:
        report['error']=str(exc)
        raise
    finally:
        (logs/'cpu_audit.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')

if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);p.add_argument('--logs',type=Path,required=True);a=p.parse_args();verify(a.build,a.logs)
