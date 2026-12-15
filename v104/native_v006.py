#!/usr/bin/env python3
"""Static cooperative bootstrap, approximate scheduling, no opcode interpreter."""
import argparse, pathlib, subprocess, shutil, json, os, re
from audit import read_archives,main_image,sha
from native_v004 import Translator as M68
from native_z80_v005 import Translator as ZBase
P=pathlib.Path
class Z80(ZBase):
 def decode(self,p):
  r=self.rom;op=r[p];q=p+1;end=False
  def byte():
   nonlocal q
   v=r[q];q+=1;return v
  def word():return byte()|(byte()<<8)
  def branch(dest,condition=None):return (f'if({condition}) ' if condition else '')+f'goto {self.target(dest)};'
  if op==0xed and r[q] in (0x42,0x52,0x62,0x72,0x44):
   ext=byte();s='zr[7]=zaddsub(0,zr[7],1,0);' if ext==0x44 else f'zsbc16({(ext>>4)&3});'
  elif op==0xcb and r[q]>=0x40:
   ext=byte();rr=ext&7;b=(ext>>3)&7;kind=ext>>6
   if kind==1:
    if rr==6:raise ValueError('BIT (HL) undocumented flags not modelled')
    s=f'{{uint8_t v=zget({rr});unsigned yes=v&(1u<<{b});zf=(zf&1)|16|(v&0x28)|(yes?0:0x44)|((yes&&{b}==7)?128:0);}}'
   else:s=f'zset({rr},zget({rr}) {"|" if kind==3 else "&~"} (1u<<{b}));'
  elif op in (0x02,0x12):s=f'zwrite(zpair({op>>4}),zr[7]);'
  elif op in (0x0a,0x1a):s=f'zr[7]=zread(zpair({op>>4}));'
  elif op==0x22:
   x=word();s=f'zwrite(0x{x:04x},zr[5]);zwrite(0x{(x+1)&65535:04x},zr[4]);'
  elif op==0x2a:
   x=word();s=f'zr[5]=zread(0x{x:04x});zr[4]=zread(0x{(x+1)&65535:04x});'
  elif op&0xc7 in (4,5):s=f'zincdec({(op>>3)&7},{op&1});'
  elif op&0xcf==0x0b:s=f'zsetpair({(op>>4)&3},zpair({(op>>4)&3})-1);'
  elif op&0xcf==9:s=f'zadd16({(op>>4)&3});'
  elif 0x80<=op<=0xbf:
   k=(op>>3)&7;v=f'zget({op&7})'
   s=f'zlogic({v},{k-4});' if 4<=k<=6 else (f'{{uint8_t operand={v};(void)zaddsub(zr[7],operand,1,0);zf=(zf&~0x28u)|(operand&0x28);}}' if k==7 else f'zr[7]=zaddsub(zr[7],{v},{int(k>=2)},{"zf&1" if k&1 else "0"});')
  elif op in (0xe6,0xee,0xf6):s=f'zlogic(0x{byte():02x},{(op-0xe6)//8});'
  elif op==0xfe:
   v=byte();s=f'(void)zaddsub(zr[7],0x{v:02x},1,0);zf=(zf&~0x28u)|(0x{v:02x}&0x28);'
  elif op&0xc7==0xc2:
   dest=word();s=branch(dest,f'zcond({(op>>3)&7})')
  elif op in (0x18,0x20,0x28,0x30,0x38,0x10):
   v=byte();dest=q+(v if v<128 else v-256);s=branch(dest,None if op==0x18 else '--zr[0]' if op==0x10 else f'zcond({(op-0x20)//8})');end=op==0x18
  elif op&0xc7==0xc0:s=f'if(zcond({(op>>3)&7})) {{zpc=zpop(); goto dispatch;}}'
  elif op&0xcf==0xc5:
   k=(op>>4)&3;s='zpush((zr[7]<<8)|zf);' if k==3 else f'zpush(zpair({k}));'
  elif op&0xcf==0xc1:
   k=(op>>4)&3;s='{uint16_t v=zpop();zr[7]=v>>8;zf=v;}' if k==3 else f'zsetpair({k},zpop());'
  elif op==0x00:s=''
  elif op==0xeb:s='{uint16_t v=zpair(1);zsetpair(1,zpair(2));zsetpair(2,v);}'
  elif op==0x07:s='{unsigned c=zr[7]>>7;zr[7]=(zr[7]<<1)|c;zf=(zf&0xc4)|(zr[7]&0x28)|c;}'
  else:return super().decode(p)
  if not end:s+=f' goto {self.target(q)};'
  return s
 def step_source(self):
  super().build();out=['static void zstep(void){switch(zpc){']
  for p,s in sorted(self.blocks.items()):
   s=re.sub(r'goto Z([0-9a-f]+);',r'{zpc=0x\1;return;}',s).replace('goto dispatch;','return;')
   out.append(f'case 0x{p:04x}: ztick(0x{p:04x}); {s}')
  for p in sorted(self.unsupported):out.append(f'case 0x{p:04x}: zstop("unsupported opcode");')
  out+=['default:zstop("untranslated target");}}']
  return '\n'.join(out)+'\n'
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--roms',type=P,default=P(__file__).parent/'roms');ap.add_argument('--out',type=P,default=P(__file__).parent/'resultats_v006');ap.add_argument('--native',action='store_true');ap.add_argument('--cc');args=ap.parse_args();out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
 _,allrom=read_archives(args.roms);r=allrom['rungun.zip'];m=main_image(r);z=r['247a05'];t=M68(m);zt=Z80(z);zs=zt.step_source();ms=t.build(t.l(4)).replace('#include "runtime.h"','#include "runtime_v006.h"\n'+zs).replace('if(argc!=3 || !load_rom(argv[1]) || !ee_load(&eeprom,argv[2]))','if(argc!=5 || !load_rom(argv[1]) || !ee_load(&eeprom,argv[2]) || !load_audio(argv[3],argv[4]))')
 (out/'combined_generated.c').write_text(ms);(out/'main_image.bin').write_bytes(m);(out/'eeprom.bin').write_bytes(r['rungun.nv']);(out/'z80_rom.bin').write_bytes(z);(out/'samples.bin').write_bytes(r['247-a06']+r['247-a07'])
 report=dict(version='0.0.6',m68_translated=len(t.blocks),z80_translated=len(zt.blocks),z80_unsupported={hex(k):v for k,v in sorted(zt.unsupported.items())},timing='approximate 1 Z80 instruction per 2 M68K instructions; no cycle timing')
 if args.native:
  cc=args.cc or shutil.which('gcc') or shutil.which('clang');exe=out/('combined.exe' if os.name=='nt' else 'combined');subprocess.run([cc,'-std=c11','-Wall','-Wextra','-Werror','-O2','-I',str(P(__file__).resolve().parent),str(out/'combined_generated.c'),'-o',str(exe)],check=True);run=subprocess.run([str(exe),*[str(out/f) for f in ('main_image.bin','eeprom.bin','z80_rom.bin','samples.bin')]],capture_output=True,text=True,timeout=30);(out/'combined_trace.txt').write_text(run.stdout+run.stderr);report['exit_code']=run.returncode;report['summary']=[l for l in run.stdout.splitlines() if l.startswith(('STOP ','Z80_STOP','SYNC ','PCM ','MAIN_SOUND'))]
 (out/'audit.json').write_text(json.dumps(report,indent=2));print(json.dumps({k:v for k,v in report.items() if k!='z80_unsupported'},indent=2))
if __name__=='__main__':main()
