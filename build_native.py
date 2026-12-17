"""One-click, local-only native development build. Never starts an emulator."""
import datetime, hashlib, json, os, re, shutil, struct, subprocess, sys, zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT))
PRIVATE=ROOT/'private'
REPORTS=ROOT/'reports'
def sha(b):return hashlib.sha256(b).hexdigest()
def rom_folder():
 candidates=[ROOT/'roms',Path.home()/'Documents/ChatGPT/Arcade Recomp/outputs/RunAndGun2_Recomp_V0.1.0_Windows_x64/roms']
 for parent in list(ROOT.parents)[:3]:candidates += [parent/'outputs/RunAndGun2_Recomp_V0.1.0_Windows_x64/roms',parent/'RunAndGun2_Recomp_V0.1.0_Windows_x64/roms']
 for p in candidates:
  if (p/'rungun2.zip').is_file() and (p/'konamigx.zip').is_file():return p
 raise RuntimeError('ROM personnelles introuvables. Placer les deux ZIP dans roms, sans les decompresser.')
def assemble(folder):
 data={}
 for archive in ('rungun2.zip','konamigx.zip'):
  with zipfile.ZipFile(folder/archive) as z:
   for n in z.namelist():
    b=z.read(n);data[(len(b),hashlib.sha1(b).hexdigest())]=b
 expected=json.loads((ROOT/'src/rom_manifest.json').read_text())
 blobs={r['name']:data[(int(r['size']),r['sha1'])] for r in expected}
 main=bytearray(0x800000);main[:0x20000]=blobs['300a01.34k']
 for name,offset in [('505uaa03.27b',0x200000),('505uaa02.31b',0x200002),('505a05.29r',0x400000),('505a04.31r',0x400002)]:
  b=blobs[name];main[offset:offset+2*len(b):4]=b[1::2];main[offset+1:offset+2*len(b):4]=b[::2]
 sound=bytearray(0x800000)
 sound[:0x40000:2]=blobs['505a06.9m'];sound[1:0x40000:2]=blobs['505a07.7m']
 (PRIVATE/'main_image.bin').write_bytes(main);(PRIVATE/'sound_padded.bin').write_bytes(sound)
 (PRIVATE/'samples.bin').write_bytes(blobs['505a23.7r']+blobs['505a22.9r'])
 return dict(main_sha256=sha(main),sound_sha256=sha(sound),rom_files_verified=len(expected))
def main():
 PRIVATE.mkdir(exist_ok=True);REPORTS.mkdir(exist_ok=True)
 linux=sys.platform.startswith('linux')
 cc=Path(shutil.which('gcc') or '/usr/bin/gcc') if linux else Path('C:/msys64/ucrt64/bin/gcc.exe')
 if linux and not cc.exists():raise RuntimeError('Installer GCC.')
 if not cc.exists():raise RuntimeError('MSYS2 UCRT64 GCC introuvable. Voir TESTEURS_FR_EN.txt pour la premiere preparation.')
 env=dict(os.environ,PATH=str(cc.parent)+os.pathsep+os.environ.get('PATH',''))
 stamp=datetime.datetime.now().strftime('%Y%m%d_%H%M%S');logdir=REPORTS/stamp;logdir.mkdir()
 result=dict(version='1.0.0',playable=True,full_game_validated=False,interactive_beta=True,native_execution=True,interpreter_fallback=False)
 print('Preparation de la recompilation native. Aucun lancement de MAME.',flush=True)
 result.update(assemble(rom_folder()))
 from prepare_graphics import prepare
 prepare(rom_folder())
 for cpu,image,folder,exe in [('main','main_image.bin','build','RunAndGun2_Native_CPU.exe'),('sound','sound_padded.bin','sound_build','RunAndGun2_Native_Sound_CPU.exe')]:
  if linux:exe=exe.removesuffix('.exe')
  dest=PRIVATE/folder;dest.mkdir(exist_ok=True)
  with (logdir/(cpu+'_build.log')).open('wb') as log:
   subprocess.run([sys.executable,str(ROOT/'src/translate_gx.py'),'--cpu',cpu,'--image',str(PRIVATE/image),'--out',str(dest)],stdout=log,stderr=subprocess.STDOUT,check=True)
   subprocess.run([str(cc),'-std=c11','-O0','-Wall','-Wextra','-Werror','-Wno-unused-function','-I',str(ROOT/'src'),str(dest/'gx_generated.c'),'-lm','-o',str(dest/exe)],env=env,stdout=log,stderr=subprocess.STDOUT,check=True)
  run=subprocess.run([str(dest/exe),str(PRIVATE/image),'1000000'],env=env,capture_output=True,timeout=30)
  (logdir/(cpu+'_run.log')).write_bytes(run.stdout+run.stderr)
  result[cpu]=dict(exit_code=run.returncode,translation=json.loads((dest/'translation.json').read_text()),summary=run.stdout.decode(errors='replace').splitlines()[-2:])
  print('Processeur '+cpu+' : compilation terminee, arret de securite consigne.',flush=True)
 with (logdir/'tests.log').open('wb') as log:
  tests=subprocess.run([sys.executable,'-m','unittest','discover','-s',str(ROOT/'tests'),'-v'],stdout=log,stderr=subprocess.STDOUT,env=env,cwd=ROOT)
  result['unit_tests_passed']=tests.returncode==0
 print('Traduction statique du DSP audio...',flush=True)
 sound=(PRIVATE/'sound_padded.bin').read_bytes();firmware=sound[0x3de8:0x4013]
 if firmware[:6]!=bytes.fromhex('01c6ba000020') or len(firmware[6:])%3:raise RuntimeError('Programme DSP inattendu')
 words=[int.from_bytes(firmware[i:i+3],'big') for i in range(6,len(firmware),3)]
 program=struct.pack('<256I',*(words+[0]*(256-len(words))))
 dspdir=PRIVATE/'dsp';dspdir.mkdir(exist_ok=True);(dspdir/'program.bin').write_bytes(program)
 for name,offset in [('dsp_coefficients.bin',0x4014),('dsp_test_coefficients.bin',0x39e2),('dsp_test_b_coefficients.bin',0x37c0)]:
  (PRIVATE/name).write_bytes(struct.pack('<256I',*struct.unpack('>256I',sound[offset:offset+1024])))
 test_words=[int.from_bytes(sound[i:i+3],'big') for i in range(0x383e,0x39e2,3)]+list(struct.unpack('<256I',program))[140:]
 test_program=struct.pack('<256I',*test_words);(dspdir/'test_program.bin').write_bytes(test_program)
 test_b_words=[int.from_bytes(sound[i:i+3],'big') for i in range(0x3696,0x37bf,3)]+test_words[99:]
 (dspdir/'test_b_program.bin').write_bytes(struct.pack('<256I',*test_b_words))
 subprocess.run([sys.executable,str(ROOT/'src/translate_dsp.py'),'--program',str(dspdir/'program.bin'),'--program',str(dspdir/'test_program.bin'),'--program',str(dspdir/'test_b_program.bin'),'--out',str(dspdir)],check=True)
 result['dsp_translation']=json.loads((dspdir/'dsp_translation.json').read_text())
 print('Integration des deux processeurs et du DSP natifs...',flush=True)
 sources=[]
 for cpu,image in [('main','main_image.bin'),('sound','sound_padded.bin')]:
  dest=PRIVATE/('cooperative_'+cpu);dest.mkdir(exist_ok=True)
  with (logdir/('integrated_'+cpu+'_build.log')).open('wb') as log:
   subprocess.run([sys.executable,str(ROOT/'src/translate_gx.py'),'--cpu',cpu,'--image',str(PRIVATE/image),'--out',str(dest),'--integrated',*(['--discover-program-pointers','--seed','0x1a62','--seed','0x151c','--seed','0x156e','--seed','0x696e','--seed','0x5418'] if cpu=='sound' else ['--discover-program-pointers','--seed','0x209f2c','--seed','0x20bf18','--seed','0x206eec','--seed','0x20bf94','--seed','0x4aa490'])],stdout=log,stderr=subprocess.STDOUT,check=True)
  sources.append(str(dest/'gx_generated.c'))
 exe=PRIVATE/('RunAndGun2_Cooperative' if linux else 'RunAndGun2_Native_Cooperative.exe')
 with (logdir/'cooperative_build.log').open('wb') as log:
  objects=[]
  for cpu,source in zip(['main','sound'],sources):
   obj=PRIVATE/(cpu+'.o');subprocess.run([str(cc),'-std=c11','-O1','-Wall','-Wextra','-Werror','-Wno-unused-function','-I',str(ROOT/'src'),'-c',source,'-o',str(obj)],env=env,stdout=log,stderr=subprocess.STDOUT,check=True);objects.append(str(obj))
  common=[str(cc),'-std=c11','-O1','-Wall','-Wextra','-Werror','-Wno-unused-function','-I',str(ROOT/'src'),'-I',str(ROOT/'gpu_v104/include'),*objects,str(dspdir/'dsp_generated.c'),str(ROOT/'src/gx_scheduler.c')]
  subprocess.run([*common,'-o',str(exe),'-lm'],env=env,stdout=log,stderr=subprocess.STDOUT,check=True)
  if linux:
   subprocess.run([*common,'-DGX_DESKTOP','-o',str(PRIVATE/'RunAndGun2'),'-l:libSDL3.so.0','-ldl','-lm'],env=env,stdout=log,stderr=subprocess.STDOUT,check=True)
  else:subprocess.run([*common,'-DGX_DESKTOP','-o',str(PRIVATE/'RunAndGun2_Native.exe'),'-lgdi32','-luser32','-lwinmm'],env=env,stdout=log,stderr=subprocess.STDOUT,check=True)

 run=subprocess.run([str(exe),str(PRIVATE/'main_image.bin'),str(PRIVATE/'sound_padded.bin'),str(PRIVATE/'samples.bin'),'500000000'],env=env,capture_output=True,timeout=100)
 text=(run.stdout+run.stderr).decode(errors='replace');(logdir/'cooperative_run.log').write_text(text)
 pcm=re.search(r'GX_PCM_SERIAL frames=(\d+) active_chip_frames=(\d+) nonzero_DSP_inputs=(\d+)',text)
 main_steps=re.search(r'GX_COOPERATIVE main_pc=[0-9a-f]+ sound_pc=[0-9a-f]+ main_steps=(\d+)',text)
 result['cooperative']={'exit_code':run.returncode,'stop_summary':text.splitlines()[-16:],'milestone':'native PCM voice progression and four serial DSP inputs; NOT full execution/gameplay validation','milestone_passed':run.returncode in (0,3) and bool(pcm) and int(pcm[3])>=48000 and bool(main_steps) and int(main_steps[1])>98569376 and 'releases=1 resets=0' in text and 'ram_copies=1' in text and not any(x in text for x in ['native DSP execution error','static translation mismatch','unsupported PCM sample format']),'execution_budget_completed':run.returncode==0,'timing':'main 4 estimated cycles/instruction; sound compiled 68000 base cycles; PCM48kHz; no full stream graph or cycle accuracy claim'}

 with (logdir/'terrain_build.log').open('wb') as log:
  subprocess.run([str(cc),'-std=c11','-O2','-Wall','-Wextra','-Werror',str(ROOT/'src/gx_terrain.c'),'-o',str(PRIVATE/'GX_Terrain_Native.exe')],env=env,stdout=log,stderr=subprocess.STDOUT,check=True)
 if (PRIVATE/'video_reference/ctrl.bin').exists():
  run=subprocess.run([str(PRIVATE/'GX_Terrain_Native.exe'),str(PRIVATE/'video_reference'),str(PRIVATE/'terrain_4_3.bmp'),str(PRIVATE/'terrain_16_9.bmp')],env=env,capture_output=True,timeout=15)
  (logdir/'terrain_run.log').write_bytes(run.stdout+run.stderr);result['terrain_exit_code']=run.returncode
 (logdir/'result.json').write_text(json.dumps(result,indent=2))
 previous=REPORTS/'build_error.log'
 if previous.exists():previous.rename(REPORTS/('previous_build_error_'+stamp+'.log'))
 print(('Beta native interactive construite; verification complete de la jouabilite encore limitee.' if result['unit_tests_passed'] and result['cooperative']['milestone_passed'] else 'Verification du point de controle incomplete : consulter les rapports.')+'\nRapports : '+str(logdir),flush=True)
 return 0 if result['unit_tests_passed'] and result['cooperative']['milestone_passed'] else 1
if __name__=='__main__':
 try:sys.exit(main())
 except Exception as e:
  import traceback
  REPORTS.mkdir(exist_ok=True);(REPORTS/'build_error.log').write_text(traceback.format_exc())
  print('Construction interrompue : '+str(e),flush=True);sys.exit(1)
