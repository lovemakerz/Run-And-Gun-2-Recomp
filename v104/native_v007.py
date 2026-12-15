#!/usr/bin/env python3
"""Static cooperative bootstrap, approximate scheduling, no opcode interpreter."""
import argparse, pathlib, subprocess, shutil, json, os, re
from audit import read_archives,main_image,sha
from native_v004 import Translator as M68
from native_v006 import Z80 as ZBase
P=pathlib.Path
class Z80(ZBase):
 def __init__(self,rom):
  super().__init__(rom);self.todo.extend([0x38,0x66]);self.target(int.from_bytes(rom[0x4552+2*0xfe:0x4554+2*0xfe],"little")) # FE command dispatch table observed at 4aa6
 def decode(self,p):
  r=self.rom;op=r[p];q=p+1
  if op==0xed and r[q] in (0x45,0x4d):return 'ziff=ziff2;zpc=zpop();goto dispatch;'
  if op==0xf3:s='ziff=ziff2=0;zei_delay=0;'
  elif op==0xfb:s='ziff=ziff2=1;zei_delay=2;'
  elif op==0x76:s='zhalted=1;'
  elif op==0x3f:s='zf=(zf&0xc4)|(zr[7]&0x28)|((zf&1)?16:1);'
  elif op==0xce:s=f'zr[7]=zaddsub(zr[7],0x{r[q]:02x},0,zf&1);';q+=1
  elif op==0x08:s='{uint8_t v=zr[7];zr[7]=zalt_a;zalt_a=v;v=zf;zf=zalt_f;zalt_f=v;}'
  elif op==0xe9:return 'zpc=zpair(2);goto dispatch;'
  elif op==0xcb and 0x40<=r[q]<0x80 and r[q]&7==6:
   bit=(r[q]>>3)&7;q+=1;s=f'{{uint16_t addr=zpair(2);uint8_t v=zread(addr);unsigned yes=v&(1u<<{bit});zf=(zf&1)|16|((addr>>8)&0x28)|(yes?0:0x44)|((yes&&{bit}==7)?128:0);}}'
  else:return super().decode(p)
  return s+f' goto {self.target(q)};'
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--roms',type=P,default=P(__file__).parent/'roms');ap.add_argument('--out',type=P,default=P(__file__).parent/'resultats_v007');ap.add_argument('--native',action='store_true');ap.add_argument('--cc');args=ap.parse_args();out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
 _,allrom=read_archives(args.roms);r=allrom['rungun.zip'];m=main_image(r);z=r['247a05'];t=M68(m);zt=Z80(z);zs=zt.step_source();ms=t.build(t.l(4)).replace('#include "runtime.h"','#include "runtime_v007.h"\n'+zs).replace('if(argc!=3 || !load_rom(argv[1]) || !ee_load(&eeprom,argv[2]))','if(argc!=5 || !load_rom(argv[1]) || !ee_load(&eeprom,argv[2]) || !load_audio(argv[3],argv[4]))')
 (out/'combined_generated.c').write_text(ms);(out/'main_image.bin').write_bytes(m);(out/'eeprom.bin').write_bytes(r['rungun.nv']);(out/'z80_rom.bin').write_bytes(z);(out/'samples.bin').write_bytes(r['247-a06']+r['247-a07'])
 report=dict(version='0.0.7',m68_translated=len(t.blocks),z80_translated=len(zt.blocks),z80_unsupported={hex(k):v for k,v in sorted(zt.unsupported.items())},timing='approximate 1 Z80 instruction per 2 M68K instructions; timer advances 4 estimated T-states per Z80 slot')
 if args.native:
  cc=args.cc or shutil.which('gcc') or shutil.which('clang');exe=out/('combined.exe' if os.name=='nt' else 'combined');subprocess.run([cc,'-std=c11','-Wall','-Wextra','-Werror','-O2','-I',str(P(__file__).resolve().parent),str(out/'combined_generated.c'),'-o',str(exe)],check=True);run=subprocess.run([str(exe),*[str(out/f) for f in ('main_image.bin','eeprom.bin','z80_rom.bin','samples.bin')]],capture_output=True,text=True,timeout=30);(out/'combined_trace.txt').write_text(run.stdout+run.stderr);report['exit_code']=run.returncode;report['summary']=[l for l in run.stdout.splitlines() if l.startswith(('STOP ','Z80_STOP','SYNC ','PCM ','MAIN_SOUND','IRQ '))]
 (out/'audit.json').write_text(json.dumps(report,indent=2));print(json.dumps({k:v for k,v in report.items() if k!='z80_unsupported'},indent=2))
if __name__=='__main__':main()
