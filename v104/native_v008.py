#!/usr/bin/env python3
"""Static cooperative bootstrap, approximate scheduling, no opcode interpreter."""
import argparse, pathlib, subprocess, shutil, json, os, re
from audit import read_archives,main_image,sha
from native_v004 import Translator as MBase, Unsupported
from native_v007 import Z80 as ZBase
P=pathlib.Path
class M68(MBase):
 def decode(self,p):
  op=self.w(p)
  if op&0xf1c0 in (0xc0c0,0x80c0) and ((op>>3)&7==0 or op&63==60):
   reg=(op>>9)&7; imm=op&63==60; src=f'0x{self.w(p+2):04x}u' if imm else f'd[{op&7}]'; div=(op&0xf1c0)==0x80c0
   return f'muldiv({reg},{src},{int(div)}); goto {self.label(p+(4 if imm else 2))};'
  if op&0xf1f8==0x41e8:
   reg=(op>>9)&7; src=op&7; disp=self.s(p+2)
   return f'a[{reg}]=a[{src}]+(uint32_t)(int32_t)({disp}); goto {self.label(p+4)};'
  if op&0xfb80==0x4880 and (op>>3)&7 in (2,3,4,5):
   mode=(op>>3)&7; reg=op&7; load=bool(op&0x400); n=4 if op&0x40 else 2; mask=self.w(p+2); q=p+4
   if (mode==4 and load) or (mode==3 and not load):raise Unsupported('illegal MOVEM mode')
   addr=f'a[{reg}]'
   if mode==5:addr+=f'+(uint32_t)(int32_t)({self.s(q)})';q+=2
   return f'movem({reg},{mode},{int(load)},{n},0x{mask:04x}u,{addr}); goto {self.label(q)};'
  return super().decode(p)
class Z80(ZBase):
 def step_source(self):
  self.build();out=['static void zstep(void){switch(zpc){']
  for p,s in sorted(self.blocks.items()):
   s=re.sub(r'goto Z([0-9a-f]+);',r'{zpc=0x\1;return;}',s).replace('goto dispatch;','return;')
   out.append(f'case 0x{p:04x}: ztick(0x{p:04x}); {s}')
  for p in sorted(self.unsupported):out.append(f'case 0x{p:04x}: zstop("unsupported opcode");')
  out+=['default:zstop("untranslated target");}}']
  return '\n'.join(out)+'\n'
 def build(self):
  while self.todo:
   p=self.todo.pop(0)
   if not 0<=p<0x8000 or len(self.blocks)>=12000:self.unsupported[p]='outside fixed ROM or budget';continue
   try:self.blocks[p]=self.decode(p)
   except (ValueError,IndexError) as e:self.unsupported[p]=str(e)
 def decode(self,p):
  r=self.rom;op=r[p];q=p+1
  if op in (0xdd,0xfd) and r[q] in (0x34,0x35,0x36,0xcb) or op in (0xdd,0xfd) and (r[q]&0xc7==0x46 and r[q]!=0x76 or 0x70<=r[q]<=0x77 and r[q]!=0x76 or 0x86<=r[q]<=0xbe and r[q]&7==6):
   idx='zix' if op==0xdd else 'ziy'; ext=r[q]; disp=r[q+1]; disp=disp if disp<128 else disp-256; a=f'(uint16_t)({idx}+({disp}))'; end=p+3
   if ext==0xcb:
    x=r[q+2]; k=x>>6; bit=(x>>3)&7
    if k!=1:raise ValueError('indexed CB non-BIT')
    body=f'{{uint16_t ad={a};uint8_t v=zread(ad);unsigned yes=v&(1u<<{bit});zf=(zf&1)|16|((ad>>8)&0x28)|(yes?0:0x44)|((yes&&{bit}==7)?128:0);}}';end+=1
   elif ext in (0x34,0x35):body=f'{{uint16_t ad={a};uint8_t v=zread(ad),c=zf&1;v=zaddsub(v,1,{ext&1},0);zf=(zf&~1u)|c;zwrite(ad,v);}}'
   elif ext==0x36:body=f'zwrite({a},0x{r[q+2]:02x});';end+=1
   elif 0x70<=ext<=0x77:body=f'zwrite({a},zr[{ext&7}]);'
   elif ext&0xc7==0x46:body=f'zr[{(ext>>3)&7}]=zread({a});'
   else:
    k=(ext>>3)&7;v=f'zread({a})';body=f'zlogic({v},{k-4});' if 4<=k<=6 else (f'{{uint8_t operand={v};(void)zaddsub(zr[7],operand,1,0);zf=(zf&~0x28u)|(operand&0x28);}}' if k==7 else f'zr[7]=zaddsub(zr[7],{v},{int(k>=2)},{"zf&1" if k&1 else "0"});')
   return body+f' goto {self.target(end)};'
  if op in (0xdd,0xfd) and r[q]==0x21:
   idx='zix' if op==0xdd else 'ziy'; val=r[q+1]|r[q+2]<<8
   return f'{idx}=0x{val:04x}; goto {self.target(p+4)};'
  if op&0xc7==0xc4:
   dest=r[q]|r[q+1]<<8;q+=2
   return f'if(zcond({(op>>3)&7})) {{zpush(0x{q:04x}); goto {self.target(dest)};}} goto {self.target(q)};'
  return super().decode(p)
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--roms',type=P,default=P(__file__).parent/'roms');ap.add_argument('--out',type=P,default=P(__file__).parent/'resultats_v008');ap.add_argument('--native',action='store_true');ap.add_argument('--cc');args=ap.parse_args();out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
 _,allrom=read_archives(args.roms);r=allrom['rungun.zip'];m=main_image(r);z=r['247a05'];t=M68(m);zt=Z80(z);zs=zt.step_source();ms=t.build(t.l(4)).replace('#include "runtime.h"','#include "runtime_v008.h"\n'+zs).replace('if(argc!=3 || !load_rom(argv[1]) || !ee_load(&eeprom,argv[2]))','if(argc!=5 || !load_rom(argv[1]) || !ee_load(&eeprom,argv[2]) || !load_audio(argv[3],argv[4]))')
 (out/'combined_generated.c').write_text(ms);(out/'main_image.bin').write_bytes(m);(out/'eeprom.bin').write_bytes(r['rungun.nv']);(out/'z80_rom.bin').write_bytes(z);(out/'samples.bin').write_bytes(r['247-a06']+r['247-a07'])
 report=dict(version='0.0.8',m68_translated=len(t.blocks),z80_translated=len(zt.blocks),m68_unsupported={hex(k):v for k,v in sorted(t.unsupported.items())},z80_unsupported={hex(k):v for k,v in sorted(zt.unsupported.items())},timing='approximate 1 Z80 instruction per 2 M68K instructions; timer advances 4 estimated T-states per Z80 slot')
 if args.native:
  cc=args.cc or shutil.which('gcc') or shutil.which('clang');exe=out/('combined.exe' if os.name=='nt' else 'combined');subprocess.run([cc,'-std=c11','-Wall','-Wextra','-Werror','-O2','-I',str(P(__file__).resolve().parent),str(out/'combined_generated.c'),'-o',str(exe)],check=True);run=subprocess.run([str(exe),*[str(out/f) for f in ('main_image.bin','eeprom.bin','z80_rom.bin','samples.bin')]],capture_output=True,text=True,timeout=30);(out/'combined_trace.txt').write_text(run.stdout+run.stderr);report['exit_code']=run.returncode;report['summary']=[l for l in run.stdout.splitlines() if l.startswith(('STOP ','Z80_STOP','SYNC ','PCM ','MAIN_SOUND','IRQ '))]
 (out/'audit.json').write_text(json.dumps(report,indent=2));print(json.dumps({k:v for k,v in report.items() if k not in ('z80_unsupported','m68_unsupported')},indent=2))
if __name__=='__main__':main()
