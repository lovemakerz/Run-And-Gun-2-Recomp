#!/usr/bin/env python3
"""Extend the verified V081 native dispatch through the full gameplay callback table."""
import argparse,json,subprocess,sys
from pathlib import Path
from native_core_v057 import M68
from native_v079 import ServiceM68,extension,patch
ROOT=Path(__file__).resolve().parent
TABLE=(0x1d96a,0x1d9ea)
def gameplay_extension(rom):
 old=M68(rom);old.build(old.l(4));assert len(old.blocks)==45893
 b,u,_=extension(rom)
 t=ServiceM68(rom);t.blocks={**old.blocks,**b};t.unsupported={**old.unsupported,**u}
 before=dict(t.blocks);boundaries=dict(t.unsupported)
 assert len(before)==48786
 targets=[t.l(p) for p in range(*TABLE,4)]
 assert len(targets)==32 and t.l(0x1d9ce)==0x1d854 and t.w(0x1d854)==0x4eb9 and t.l(0x1d856)==0x1cf3a and t.w(TABLE[1])==0x81b0
 assert all(p%2==0 and 0x1cf3a<=p<=0x1d946 for p in targets)
 for p in targets:t.enqueue(p)
 t.build(t.l(4))
 assert all(t.blocks.get(k)==v for k,v in before.items())
 assert all(p in t.blocks for p in targets)
 assert t.unsupported==boundaries, 'Unexpected new unsupported instructions'
 added={p:c for p,c in t.blocks.items() if p not in before}
 assert 0x1d854 in added
 return added,targets

def apply(out):
 blocks,targets=gameplay_extension((out/'main_image.bin').read_bytes())
 src=out/'combined_generated.c';source=src.read_text()
 # Ensure only new labels are appended; old translation remains unmodified.
 assert all(f'L{p:06x}:' not in source for p in blocks)
 src.write_text(patch(source,blocks,{}),encoding='utf-8',newline='\n')
 audit=out/'audit.json';report=json.loads(audit.read_text());report.update(version='0.0.97',m68_translated=report['m68_translated']+len(blocks),gameplay_new_blocks=len(blocks),gameplay_callback_targets=[hex(p) for p in targets]);audit.write_text(json.dumps(report,indent=2)+'\n')
 print(f'GAMEPLAY +{len(blocks)} blocks, {len(set(targets))} unique callbacks verified',flush=True)
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--roms',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args();out=a.out.resolve()
 subprocess.run([sys.executable,str(ROOT/'native_v081.py'),'--roms',str(a.roms.resolve()),'--out',str(out)],check=True)
 apply(out)
