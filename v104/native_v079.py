#!/usr/bin/env python3
"""Extend the V078 generated native dispatch with the original service-mode tables."""
import argparse,json,re,subprocess,sys
from pathlib import Path
from native_core_v057 import M68
ROOT=Path(__file__).resolve().parent
# Explicit ROM pointer tables identified from LEA/indexed JMP in service routines.
TABLES=((0x35be0,0x35c9c),(0x35db0,0x35dbc),(0x35e28,0x35e40),(0x36c0a,0x36c52),(0x231896,0x2318be),(0x24894,0x248a4))
class ServiceM68(M68):
 def enqueue(self,p):
  # The ROM region holds service strings and parameter tables, not routines.
  # Keep old labels untouched, and let direct references to data fail closed.
  if 0x35000<=p<0x37000:return
  super().enqueue(p)
 def decode(self,p):
  op=self.w(p)
  if p in (0x263ca,0x263cc) and op in (0xc512,0x8312):
   reg=(op>>9)&7;dst=op&7;oper='&' if op>>12==12 else '|'
   return f'{{uint32_t val=bus_read(a[{dst}],1){oper}d[{reg}];nz(val,1);bus_write(a[{dst}],val,1);}} goto {self.label(p+2)};'
  if op==0xd15d:
   return f'{{uint32_t val=alu_add(bus_read(a[5],2),d[0],2);bus_write(a[5],val,2);a[5]+=2;}} goto {self.label(p+2)};'
  return super().decode(p)
def extension(rom):
 old=M68(rom);old.build(old.l(4));assert len(old.blocks)==45893
 t=ServiceM68(rom);t.blocks=dict(old.blocks);t.unsupported=dict(old.unsupported)
 assert t.l(0x35be0)==0x2359e and t.w(0x2359c)==0x4ed6
 targets=[t.l(p) for lo,hi in TABLES for p in range(lo,hi,4)]
 for p in targets:
  assert (0x2359e<=p<0x27000 or 0x205d52<=p<0x207000) and p%2==0,hex(p)
  t.enqueue(p)
 t.build(t.l(4));assert all(t.blocks.get(k)==v for k,v in old.blocks.items())
 assert all(p in t.blocks for p in targets)
 blocks={p:c for p,c in t.blocks.items() if p not in old.blocks};unsupported={p:c for p,c in t.unsupported.items() if p not in old.unsupported}
 return blocks,unsupported,targets
def patch(source,blocks,unsupported):
 labels=sorted(set(blocks)|set(unsupported));marker='default: stop("untranslated indirect target"); }'
 assert source.count(marker)==1 and source.rstrip().endswith('}')
 cases=''.join(f'case 0x{p:x}u: goto L{p:06x};\n' for p in labels)
 source=source.replace(marker,cases+marker,1)
 lines=[]
 for p in labels:
  if p in blocks:lines.append(f'L{p:06x}: if(irq5_ready()){{pc=enter_irq5(0x{p:x}u);goto dispatch;}} tick(0x{p:x}u); {blocks[p]}')
  else:lines.append(f'L{p:06x}: pc=0x{p:x}u; stop("unsupported instruction or target");')
 return source.rstrip()[:-1]+'\n'+'\n'.join(lines)+'\n}\n'
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--roms',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args();out=a.out.resolve()
 subprocess.run([sys.executable,str(ROOT/'native_v078.py'),'--roms',str(a.roms.resolve()),'--out',str(out)],check=True)
 blocks,unsupported,targets=extension((out/'main_image.bin').read_bytes())
 src=out/'combined_generated.c';src.write_text(patch(src.read_text(),blocks,unsupported),encoding='utf-8',newline='\n')
 audit=out/'audit.json';report=json.loads(audit.read_text());report.update(version='0.0.79',m68_translated=report['m68_translated']+len(blocks),service_new_blocks=len(blocks),service_targets=[hex(p) for p in targets],service_new_boundaries={hex(p):v for p,v in unsupported.items()});report['m68_unsupported'].update(report['service_new_boundaries']);audit.write_text(json.dumps(report,indent=2)+'\n')
 print(f'SERVICE translated +{len(blocks)} blocks; {len(set(targets))} unique table targets; {len(unsupported)} explicit boundaries')
if __name__=='__main__':main()
