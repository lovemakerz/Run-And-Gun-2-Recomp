#!/usr/bin/env python3
"""Fail-closed AOT Z80 bootstrap. No dynamic opcode interpreter."""
import argparse, pathlib, subprocess, shutil, os, json
from audit import read_archives, sha
P=pathlib.Path
class Translator:
 def __init__(self,rom): self.rom=rom; self.blocks={}; self.unsupported={}; self.todo=[0]
 def target(self,p):
  if p not in self.blocks and p not in self.unsupported and p not in self.todo:self.todo.append(p)
  return f'Z{p:04x}'
 def decode(self,p):
  r=self.rom; op=r[p]; q=p+1; end=False
  def byte():
   nonlocal q
   v=r[q];q+=1;return v
  def word():return byte()|(byte()<<8)
  if op==0xf3:s='ziff=0;'
  elif op==0xed:
   ext=byte()
   if ext==0x56:s='zim=1;'
   elif ext==0xb0:s=f'zldir_once(); if(zpair(0)) goto {self.target(p)};'
   else:raise ValueError(f'ED {ext:02x}')
  elif op==0xc3:s=f'goto {self.target(word())};';end=True
  elif op==0xcd:
   dest=word();s=f'zpush(0x{q:04x}); goto {self.target(dest)};';self.target(q);end=True
  elif op==0xc9:s='zpc=zread(zsp); zsp++; zpc|=(uint16_t)zread(zsp)<<8; zsp++; goto dispatch;';end=True
  elif op&0xcf==0x01:s=f'zsetpair({(op>>4)&3},0x{word():04x});'
  elif op&0xcf==0x03:s=f'zsetpair({(op>>4)&3},zpair({(op>>4)&3})+1);'
  elif op&0xc7==0x06:s=f'zset({(op>>3)&7},0x{byte():02x});'
  elif 0x40<=op<=0x7f and op!=0x76:s=f'zset({(op>>3)&7},zget({op&7}));'
  elif op==0x32:s=f'zwrite(0x{word():04x},zr[7]);'
  elif op==0x3a:s=f'zr[7]=zread(0x{word():04x});'
  else:raise ValueError(f'opcode {op:02x}')
  if not end:s+=f' goto {self.target(q)};'
  return s
 def build(self):
  while self.todo:
   p=self.todo.pop(0)
   if p>=0x8000 or len(self.blocks)>2000:self.unsupported[p]='outside fixed ROM or budget';continue
   try:self.blocks[p]=self.decode(p)
   except (ValueError,IndexError) as e:self.unsupported[p]=str(e)
  labels=sorted(set(self.blocks)|set(self.unsupported))
  out=['#include "z80_runtime.h"','int main(int argc,char **argv){','if(argc!=2){return 2;} FILE *f=fopen(argv[1],"rb"); if(!f)return 2; size_t n=fread(zrom,1,sizeof zrom,f); int extra=fgetc(f); fclose(f); if(n!=sizeof zrom||extra!=EOF)return 2;','goto dispatch;','dispatch: switch(zpc){']
  out += [f'case 0x{p:04x}: goto Z{p:04x};' for p in labels]
  out+=['default:zstop("untranslated return");}']
  out += [f'Z{p:04x}: ztick(0x{p:04x}); {self.blocks[p]}' if p in self.blocks else f'Z{p:04x}: zpc=0x{p:04x}; zstop("unsupported opcode");' for p in labels]
  return '\n'.join(out+['}'])+'\n'
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--roms',type=P,default=P(__file__).parent/'roms');ap.add_argument('--out',type=P,default=P(__file__).parent/'resultats_v005');ap.add_argument('--native',action='store_true');ap.add_argument('--cc');args=ap.parse_args();out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
 _,data=read_archives(args.roms);rom=data['rungun.zip']['247a05'];t=Translator(rom);(out/'z80_generated.c').write_text(t.build());(out/'z80_rom.bin').write_bytes(rom)
 report=dict(version='0.0.5',sha256=sha(rom),translated=len(t.blocks),unsupported={hex(k):v for k,v in sorted(t.unsupported.items())})
 if args.native:
  cc=args.cc or shutil.which('gcc') or shutil.which('clang');exe=out/('z80_bootstrap.exe' if os.name=='nt' else 'z80_bootstrap');subprocess.run([cc,'-std=c11','-Wall','-Wextra','-Werror','-O2','-I',str(P(__file__).resolve().parent),str(out/'z80_generated.c'),'-o',str(exe)],check=True);run=subprocess.run([str(exe),str(out/'z80_rom.bin')],capture_output=True,text=True,timeout=10);(out/'z80_trace.txt').write_text(run.stdout+run.stderr);report['exit_code']=run.returncode;report['summary']=next((l for l in run.stdout.splitlines() if l.startswith('Z80_STOP')), '')
 (out/'z80_audit.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
if __name__=='__main__':main()
