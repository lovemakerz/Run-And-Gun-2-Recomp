#!/usr/bin/env python3
"""Headless regression suite for the original Konami service mode.
No player save is read or written. Only copies of the generated factory EEPROM
are used. Guest code runs normally; no BIOS state is injected or forced.
"""
import argparse
import concurrent.futures
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parent
FIXTURE=ROOT/'tests_v081'/'rejeu_v080.txt'
NAMES=['IO_CHECK','SCREEN_CHECK','COLOR_CHECK','MASK_ROM_CHECK','DIP_SWITCH_SETTINGS','SOUND_OPTIONS','GAME_OPTIONS','COIN_OPTIONS','GAME_MODE']
ASSETS=('main_image.bin','z80_rom.bin','samples.bin','terrain.bin','sprites.bin','text.bin')
ARGS=('main_image.bin','eeprom.bin','z80_rom.bin','samples.bin','palette.ppm','video_state.bin','video_checkpoint.bin','video_intro.bin')


def scenario(index):
    replay=FIXTURE.read_text(encoding='ascii')
    if index=='replay':return replay,3600
    if index=='reload':return '',1000
    prefix='\n'.join(line for line in replay.splitlines() if int(line.split()[0])<1034)+'\n'
    events=[];t=1080
    def key(mask,port=1,dt=18):
        nonlocal t
        events.append(f'{t} {t+6} {port} {mask}');t+=dt
    for _ in range(index):key(8)
    key(16,dt=65)
    if index==0:
        for k in (1,2,4,8,16,32,64,128):key(k)
        key(160,dt=30) # single-controller START+B -> original P1+P2 START
    elif index in (1,2):
        for k in (1,2,4,8):key(k)
        key(16,dt=60)
    elif index==3:
        t+=3000;key(16,dt=100) # allow actual sample-ROM checks to complete
    elif index==4:
        for k in (2,8,2,8,1,8,2):key(k)
        key(16,dt=70)
    elif index==6:
        for k in (2,8,2,8,8,16):key(k)
        key(16,dt=65);key(16,dt=100)
    elif index in (5,7):
        for k in (2,1,8)*8+(2,1):key(k)
        key(16,dt=65);key(16,dt=100)
    return prefix+'\n'.join(events)+'\n',t+160


def verify(folder,logs,workers=2):
    folder=Path(folder).resolve();logs=Path(logs).resolve();logs.mkdir(parents=True,exist_ok=True)
    exe=folder/('RunAndGun.exe' if os.name=='nt' else 'RunAndGun')
    factory=(folder/'eeprom.bin').read_bytes()
    if len(factory)!=128:raise RuntimeError('EEPROM usine invalide')
    def run(index,initial=factory):
        name=NAMES[index] if isinstance(index,int) else index.upper()
        script,limit=scenario(index)
        with tempfile.TemporaryDirectory(prefix='bios-test-',dir=logs) as temp:
            work=Path(temp)
            for n in ASSETS:shutil.copyfile(folder/n,work/n)
            (work/'eeprom.bin').write_bytes(initial)
            (work/'script.txt').write_text(script,encoding='ascii')
            env={k:v for k,v in os.environ.items() if not k.upper().startswith('RUNGUN_')}
            env.update(RUNGUN_BIOS_TRACE='1',RUNGUN_LIVE='script',RUNGUN_LIVE_SCRIPT='script.txt',RUNGUN_TEST_SERVICE_FRAME='0' if index=='reload' else '1034',RUNGUN_LIVE_LIMIT=str(limit),RUNGUN_LIVE_SAMPLE='120',RUNGUN_GFX_TERRAIN='terrain.bin',RUNGUN_GFX_SPRITES='sprites.bin',RUNGUN_GFX_TEXT='text.bin',RUNGUN_PCM_ADVANCE='1',RUNGUN_AUDIO_LIVE='0',RUNGUN_EEPROM_SAVE='eeprom.bin')
            out=logs/f'bios_{name}.log';host=logs/f'bios_{name}_hote.log'
            with out.open('wb') as stdout,host.open('wb') as stderr:
                proc=subprocess.run([str(exe),*ARGS],cwd=work,env=env,stdout=stdout,stderr=stderr,timeout=900,**({'creationflags':subprocess.CREATE_NO_WINDOW} if os.name=='nt' else {}))
            saved=(work/'eeprom.bin').read_bytes()
        guest=out.read_text(encoding='utf-8',errors='replace');h=host.read_text(encoding='utf-8',errors='replace')
        states=re.findall(r'BIOS_STATE frame=\d+ state=([0-9a-f]{8})',h)
        checks={'normal_end':proc.returncode==0 and f'LIVE END frame={limit} ' in guest and 'STOP PC=' not in guest and 'Z80_STOP' not in guest,'valid_eeprom':len(saved)==128 and 'EEPROM_SAVE_FAILED' not in h and 'invalid=0' in h}
        if isinstance(index,int):
            checks['opened']=any(s.startswith(f'03{index:02x}') for s in states)
            if index in (0,1,2,3,4,7):checks['returned']=any(s.startswith(f'03{index:02x}02') or s.startswith(f'03{index:02x}03') for s in states) and any(s.startswith(f'02{index:02x}') for s in states[states.index(next(s for s in states if s.startswith(f'03{index:02x}'))):]) if checks['opened'] else False
            if index==1:checks['screen_gap_handled']='BIOS_SCREEN_GAP_WRITE' in h
            if index==6:checks['settings_saved']=saved!=initial and 'EEPROM_SAVED' in h
            if index==8:checks['returned_game']=bool(re.search(r'LIVE_SCENE frame=(?:1[3-9]\d\d|[2-9]\d{3}) scene=01/',h))
        if index in (3,'replay'):
            checks['sprite_checksums']='BIOS_SPRITE_SUMS 1a50 c6a7 19a9 4ecf reads=8388608' in h
            checks['terrain_checksum']='BIOS_TERRAIN_SUM 4ede reads=2097152' in h
            if index==3:checks['sample_checksums']='Z80_REPLY PC=0a33 VALUE=03' in guest
        if index=='reload':checks['save_preserved']=saved==initial
        result={'name':name,'frames':limit,'code':proc.returncode,'checks':checks,'states':states,'ok':all(checks.values())}
        print(f"BIOS {name}: {'OK' if result['ok'] else 'ECHEC'} ({limit} images)",flush=True)
        return result,saved
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1,min(4,workers))) as pool:
        items=list(pool.map(run,[0,1,2,3,4,5,6,7,8,'replay']))
    results=[r for r,_ in items]
    results.append(run('reload',items[6][1])[0])
    report={'version':'0.0.81','results':results,'passed':sum(x['ok'] for x in results),'total':len(results),'frames':sum(x['frames'] for x in results)}
    (logs/'bios_audit.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    if report['passed']!=report['total']:raise RuntimeError('Audit BIOS incomplet : consulter bios_audit.json.')
    return report

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);p.add_argument('--logs',type=Path,required=True);p.add_argument('--workers',type=int,default=2);a=p.parse_args();verify(a.build,a.logs,a.workers)
