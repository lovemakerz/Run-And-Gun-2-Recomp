"""Assemble user-owned graphics only into the local private cache."""
import hashlib,json,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parent
def prepare(folder):
 data={}
 for name in ['rungun2.zip','konamigx.zip']:
  with zipfile.ZipFile(folder/name) as z:
   for name in z.namelist():
    b=z.read(name);data[(len(b),hashlib.sha1(b).hexdigest())]=b
 expected=json.loads((ROOT/'src/rom_manifest.json').read_text())
 blobs={r['name']:data[(int(r['size']),r['sha1'])] for r in expected}
 out=ROOT/'private/graphics';out.mkdir(parents=True,exist_ok=True)
 ttl=bytearray(0x200000);ttl[::2]=blobs['505a21.11r'];ttl[1::2]=blobs['505a20.11m']
 sprites=bytearray(0x1800000)
 for group,names in enumerate([['505a19.14r','505a15.18r','505a11.23r'],['505a17.16r','505a13.21r','505a09.25r'],['505a18.18m','505a14.14m','505a10.23m'],['505a16.16m','505a12.21m','505a08.25m']]):
  for lane,name in enumerate(names):
   b=blobs[name];start=group*0x600000+lane*2
   sprites[start:start+len(b)*3:6]=b[::2];sprites[start+1:start+len(b)*3:6]=b[1::2]
 for name,b in [('ttl.bin',ttl),('sprites.bin',sprites),('terrain.bin',blobs['505a24.22h'])]:(out/name).write_bytes(b)
 print('Graphics verified and assembled locally; no ROM data packaged.')
if __name__=='__main__':
 from build_native import rom_folder
 prepare(rom_folder())
