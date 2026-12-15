"""Collect public diagnostics, never ROM, BIOS, save or audio data."""
from pathlib import Path
import datetime,zipfile
root=Path(__file__).resolve().parents[1]
name=root/('RAPPORT_RUNANDGUN2_V100_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S')+'.zip')
with zipfile.ZipFile(name,'w',zipfile.ZIP_DEFLATED) as z:
 for folder in ['diagnostics','reports']:
  for p in (root/folder).rglob('*'):
   if p.is_file() and p.suffix in ['.log','.json'] and p.stat().st_size<12000000:z.write(p,p.relative_to(root))
 # F12 explicitly saves recent game images and display-device state.
 traces=sorted((root/'diagnostics').glob('video_*.gxtrace'),key=lambda p:p.stat().st_mtime,reverse=True)
 for trace in traces[:2]:
  if trace.stat().st_size<=64*1024*1024:z.write(trace,trace.relative_to(root))
 p=root/'native_settings.ini' 
 if p.is_file():z.write(p,p.name)
print('Rapport cree / Report created: '+str(name))
