#!/usr/bin/env python3
"""Bounded static 68000 bootstrap translation, not a complete CPU or board."""
import argparse, pathlib, struct, subprocess, shutil, json, os, re
from audit import read_archives, main_image, sha
P=pathlib.Path
class Unsupported(Exception): pass
class Translator:
 def __init__(self,rom): self.rom=rom; self.blocks={}; self.unsupported={}; self.todo=[]
 def w(self,p): return struct.unpack_from('>H',self.rom,p)[0]
 def l(self,p): return struct.unpack_from('>I',self.rom,p)[0]
 def s(self,p): return struct.unpack_from('>h',self.rom,p)[0]
 def enqueue(self,p):
  if p%2==0 and 0<=p<len(self.rom)-1 and p not in self.blocks and p not in self.unsupported and p not in self.todo: self.todo.append(p)
 def label(self,p): self.enqueue(p); return f'L{p:06x}'
 def decode(self,pc):
  op=self.w(pc); q=pc+2; lines=[]; terminal=False
  def w():
   nonlocal q
   v=self.w(q); q+=2; return v
  def l():
   nonlocal q
   v=self.l(q); q+=4; return v
  def ea(mode,reg,n,write=False):
   nonlocal q
   if mode==0: return ('d',reg,'','')
   if mode==1: return ('a',reg,'','')
   if mode==2: return ('m',f'a[{reg}]','','')
   inc=2 if n==1 and reg==7 else n
   if mode==3: return ('m',f'a[{reg}]','',f'a[{reg}]+={inc}u;')
   if mode==4: return ('m',f'a[{reg}]',f'a[{reg}]-={inc}u;','')
   if mode==5:
    v=w(); v=v if v<32768 else v-65536
    return ('m',f'a[{reg}]+(uint32_t)(int32_t)({v})','','')
   if mode==7 and reg==0:
    v=w(); v=v if v<32768 else v-65536
    return ('m',f'0x{v&0xffffffff:08x}u','','')
   if mode==7 and reg==1: return ('m',f'0x{l():08x}u','','')
   if mode==6 or (mode==7 and reg==3):
    base=q; ext=w(); idx=(ext>>12)&7; typ='a' if ext&0x8000 else 'd'; v=ext&255; v=v if v<128 else v-256
    index=f'{typ}[{idx}]' if ext&0x800 else f'(uint32_t)(int32_t)(int16_t){typ}[{idx}]'
    scale=(ext>>9)&3
    index=f'(({index})<<{scale})'
    if ext&0x100:
     if ext&8:raise Unsupported('reserved full extension bit 3')
     bd=(ext>>4)&3
     if bd==0:raise Unsupported('reserved base displacement')
     displacement=0
     if bd==2:displacement=self.s(q);q+=2
     elif bd==3:displacement=int.from_bytes(self.rom[q:q+4],'big',signed=True);q+=4
     b=f'a[{reg}]' if mode==6 else f'0x{base:x}u'
     if ext&0x80:b='0u'
     if ext&0x40:index='0u'
     indirect=ext&7
     outer=0
     if indirect in (2,6):outer=self.s(q);q+=2
     elif indirect in (3,7):outer=int.from_bytes(self.rom[q:q+4],'big',signed=True);q+=4
     if indirect==4:raise Unsupported('reserved memory indirect mode')
     start=f'({b}+(uint32_t)(int32_t)({displacement}))'
     if indirect==0:address=f'({start}+{index})'
     elif indirect<=3:address=f'(bus_read({start}+{index},4)+(uint32_t)(int32_t)({outer}))'
     else:address=f'(bus_read({start},4)+{index}+(uint32_t)(int32_t)({outer}))'
     return ('m',address,'','')
    b=f'a[{reg}]' if mode==6 else f'0x{base:x}u'
    return ('m',f'{b}+{index}+(uint32_t)(int32_t)({v})','','')
   if mode==7 and reg==2 and not write:
    base=q; v=w(); v=v if v<32768 else v-65536
    return ('m',f'0x{(base+v)&0xffffffff:x}u','','')
   if mode==7 and reg==4 and not write: return ('i',f'0x{(l() if n==4 else w()) & ((1<<(8*n))-1):x}u','','')
   raise Unsupported('EA')
  def read(e,n):
   k,v,pre,post=e; lines.append(pre)
   expr=f'{k}[{v}]' if k in ('a','d') else f'bus_read({v},{n})' if k=='m' else v
   lines.append(f'tmp={expr};'); lines.append(post)
  def write(e,n):
   k,v,pre,post=e; lines.append(pre)
   if k=='d': lines.append(f'd[{v}]=(d[{v}]&~mask({n}))|(tmp&mask({n}));')
   elif k=='a': lines.append(f'a[{v}]='+ ('(uint32_t)(int32_t)(int16_t)tmp;' if n==2 else 'tmp;'))
   elif k=='m': lines.append(f'bus_write({v},tmp,{n});')
   else: raise Unsupported('destination')
   lines.append(post)
  def rmw(e,n,expr):
   k,v,pre,post=e
   if k not in ('d','m'): raise Unsupported('RMW destination')
   lines.append(pre)
   if k=='m': lines.append(f'addr={v}; tmp=bus_read(addr,{n});')
   else: lines.append(f'tmp=d[{v}];')
   lines.append(expr)
   if k=='m': lines.append(f'bus_write(addr,tmp,{n});')
   else: lines.append(f'd[{v}]=(d[{v}]&~mask({n}))|(tmp&mask({n}));')
   lines.append(post)
  if op==0x46fc: lines.append(f'sr=0x{w():x}u;')
  elif op==0x4e71: pass
  elif op&0xf100==0x7000:
   v=op&255; v=v if v<128 else v-256; reg=(op>>9)&7; lines.append(f'd[{reg}]=(uint32_t)(int32_t)({v}); nz(d[{reg}],4);')
  elif op>>12 in (1,2,3):
   n={1:1,2:4,3:2}[op>>12]; src=ea((op>>3)&7,op&7,n); dst=ea((op>>6)&7,(op>>9)&7,n,True)
   if n==1 and (src[0]=='a' or dst[0]=='a'): raise Unsupported('MOVE.B An')
   read(src,n); write(dst,n)
   if dst[0]!='a': lines.append(f'nz(tmp,{n});')
  elif op&0xfff8==0x4840:
   reg=op&7; lines.append(f'd[{reg}]=(d[{reg}]<<16)|(d[{reg}]>>16); nz(d[{reg}],4);')
  elif op&0xf1ff==0x41f9:
   target=l(); reg=(op>>9)&7; lines.append(f'a[{reg}]=0x{target:x}u;')
   # A0/A1 are used as continuation addresses in this bootstrap; include candidate labels.
   if reg in (0,1,2) and target<len(self.rom): self.enqueue(target)
  elif op&0xfff8==0x51c8:
   dest=pc+2+self.s(q); q+=2; reg=op&7; lines.append(f'd[{reg}]=(d[{reg}]&0xffff0000u)|((d[{reg}]-1u)&0xffffu); if((d[{reg}]&0xffffu)!=0xffffu) goto {self.label(dest)};')
  elif op>>12==6:
   cc=(op>>8)&15; disp=op&255
   if disp==255: disp=int.from_bytes(self.rom[q:q+4],'big',signed=True);q+=4
   elif disp==0: disp=self.s(q); q+=2
   elif disp>=128: disp-=256
   dest=pc+2+disp
   if cc==1: lines.append(f'a[7]-=4; bus_write(a[7],0x{q:x}u,4); goto {self.label(dest)};'); self.enqueue(q); terminal=True
   elif cc==0: lines.append(f'goto {self.label(dest)};'); terminal=True
   else: lines.append(f'if(cond({cc})) goto {self.label(dest)};')
  elif op in (0x4ef9,0x4eb9):
   dest=l()
   if op==0x4eb9: lines.append(f'a[7]-=4; bus_write(a[7],0x{q:x}u,4);'); self.enqueue(q)
   lines.append(f'goto {self.label(dest)};'); terminal=True
  elif op&0xfff8==0x4ed0: lines.append(f'pc=a[{op&7}]; goto dispatch;'); terminal=True
  elif op==0x4e75: lines.append('pc=bus_read(a[7],4); a[7]+=4; goto dispatch;'); terminal=True
  elif op&0xff00==0x0800 or (op&0xf100)==0x0100 and (op>>3)&7!=1:
   mode=(op>>3)&7; n=4 if mode==0 else 1; kind=(op>>6)&3
   bit=f'{w()}u' if op&0xff00==0x0800 else f'd[{(op>>9)&7}]'
   e=ea(mode,op&7,n,kind!=0)
   if e[0] not in ('d','m'): raise Unsupported('bit EA')
   lines.append(f'bitmask=1u<<(({bit})%{n*8}u);')
   flags='sr=(sr&~4u)|((tmp&bitmask)?0u:4u);'
   if kind==0: read(e,n); lines.append(flags)
   else: rmw(e,n,flags+['','tmp^=bitmask;','tmp&=~bitmask;','tmp|=bitmask;'][kind])
  elif op>>12==0xb and (op>>6)&7 in (0,1,2,3,7):
   form=(op>>6)&7; n={0:1,1:2,2:4,3:2,7:4}[form]; reg=(op>>9)&7; e=ea((op>>3)&7,op&7,n); read(e,n)
   if form in (3,7): lines.append(f'alu_sub(a[{reg}],'+ ('(uint32_t)(int32_t)(int16_t)tmp' if n==2 else 'tmp')+',4,0);')
   else: lines.append(f'alu_sub(d[{reg}],tmp,{n},0);')
  elif (op&0xff00) in (0x0000,0x0200,0x0400,0x0600,0x0a00,0x0c00) and (op>>6)&3!=3 and op&63 not in (0x3c,):
   kind=op&0xff00; n=1<<((op>>6)&3); value=(l() if n==4 else w()) & ((1<<(8*n))-1); e=ea((op>>3)&7,op&7,n,kind!=0x0c00)
   if e[0] not in ('d','m'): raise Unsupported('immediate EA')
   if kind==0x0c00: read(e,n); lines.append(f'alu_sub(tmp,0x{value:x}u,{n},0);')
   else:
    expr={0x0000:f'tmp|=0x{value:x}u; nz(tmp,{n});',0x0200:f'tmp&=0x{value:x}u; nz(tmp,{n});',0x0a00:f'tmp^=0x{value:x}u; nz(tmp,{n});',0x0400:f'tmp=alu_sub(tmp,0x{value:x}u,{n},1);',0x0600:f'tmp=alu_add(tmp,0x{value:x}u,{n});'}[kind]
    rmw(e,n,expr)
  elif (op&0xff00) in (0x4200,0x4400,0x4600,0x4a00) and (op>>6)&3!=3:
   n=1<<((op>>6)&3); kind=op&0xff00; e=ea((op>>3)&7,op&7,n,kind!=0x4a00)
   if e[0] not in ('d','m'): raise Unsupported('unary EA')
   if kind==0x4a00: read(e,n); lines.append(f'nz(tmp,{n});')
   else: rmw(e,n,{0x4200:f'tmp=0; nz(tmp,{n});',0x4400:f'tmp=alu_sub(0,tmp,{n},1);',0x4600:f'tmp=~tmp; nz(tmp,{n});'}[kind])
  elif op>>12 in (8,0xc) and (op>>6)&7 in (0,1,2):
   n=1<<((op>>6)&3); reg=(op>>9)&7; e=ea((op>>3)&7,op&7,n); read(e,n)
   oper='|' if op>>12==8 else '&'; lines.append(f'tmp=d[{reg}]{oper}tmp; d[{reg}]=(d[{reg}]&~mask({n}))|(tmp&mask({n})); nz(tmp,{n});')
  elif op>>12 in (0xd,9) and (op>>6)&7 in (0,1,2,3,7):
   form=(op>>6)&7; n={0:1,1:2,2:4,3:2,7:4}[form]; reg=(op>>9)&7; e=ea((op>>3)&7,op&7,n); read(e,n)
   if form in (3,7): lines.append(f'a[{reg}]'+ ('+=' if op>>12==0xd else '-=')+ ('(uint32_t)(int32_t)(int16_t)tmp;' if n==2 else 'tmp;'))
   else:
    expr=f'alu_add(d[{reg}],tmp,{n})' if op>>12==0xd else f'alu_sub(d[{reg}],tmp,{n},1)'
    lines.append(f'tmp={expr}; d[{reg}]=(d[{reg}]&~mask({n}))|(tmp&mask({n}));')
  elif op>>12==5 and (op>>6)&3!=3:
   n=1<<((op>>6)&3); val=(op>>9)&7 or 8; e=ea((op>>3)&7,op&7,n,True); sub=bool(op&0x100)
   if e[0]=='a':
    if n==1: raise Unsupported('quick byte An')
    lines.append(f'a[{e[1]}]'+('-=' if sub else '+=')+f'{val}u;')
   else: rmw(e,n,f'tmp=alu_sub(tmp,{val}u,{n},1);' if sub else f'tmp=alu_add(tmp,{val}u,{n});')
  elif op>>12==0xe and (op>>6)&3!=3:
   n=1<<((op>>6)&3); reg=op&7; kind=(op>>3)&3; left=bool(op&0x100); count=(op>>9)&7
   expr=f'd[{count}]&63u' if op&0x20 else f'{count or 8}u'
   lines.append(f'tmp=shift_op(d[{reg}],{n},{expr},{kind},{int(left)}); d[{reg}]=(d[{reg}]&~mask({n}))|(tmp&mask({n}));')
  else: raise Unsupported(f'opcode {op:04x}')
  if not terminal: lines.append(f'goto {self.label(q)};')
  return ' '.join(lines)
 def build(self,start,limit=8000):
  self.enqueue(start)
  while self.todo and len(self.blocks)+len(self.unsupported)<limit:
   p=self.todo.pop(0)
   try: self.blocks[p]=self.decode(p)
   except (Unsupported,struct.error) as e: self.unsupported[p]=str(e)
  # All outstanding or invalid direct targets get an explicit boundary, never decoded at runtime.
  for p in self.todo: self.unsupported[p]='translation budget'
  for code in self.blocks.values():
   for s in re.findall(r'goto L([0-9a-f]+)',code):
    p=int(s,16)
    if p not in self.blocks and p not in self.unsupported: self.unsupported[p]='invalid direct target'
  labels=sorted(set(self.blocks)|set(self.unsupported))
  out=['#include "runtime.h"','int main(int argc,char **argv){','uint32_t tmp=0,addr=0,bitmask=0; (void)addr; (void)bitmask;','if(argc!=3 || !load_rom(argv[1]) || !ee_load(&eeprom,argv[2])) return 2;',f'a[7]=0x{self.l(0):x}u; goto L{start:06x};','dispatch: switch(pc){']
  out.extend(f'case 0x{p:x}u: goto L{p:06x};' for p in labels)
  out+=['default: stop("untranslated indirect target"); }']
  for p in labels:
   if p in self.blocks: out.append(f'L{p:06x}: tick(0x{p:x}u); {self.blocks[p]}')
   else: out.append(f'L{p:06x}: pc=0x{p:x}u; stop("unsupported instruction or target");')
  out+=['}']; return '\n'.join(out)+'\n'
def main():
 ap=argparse.ArgumentParser(); ap.add_argument('--roms',type=P,default=P(__file__).parent/'roms'); ap.add_argument('--out',type=P,default=P(__file__).parent/'resultats_v004'); ap.add_argument('--native',action='store_true'); args=ap.parse_args(); args.out.mkdir(parents=True,exist_ok=True)
 _,data=read_archives(args.roms); rom=main_image(data['rungun.zip']); t=Translator(rom); source=t.build(t.l(4)); out=args.out.resolve(); (out/'bootstrap_generated.c').write_text(source); (out/'main_image.bin').write_bytes(rom); (out/'eeprom.bin').write_bytes(data['rungun.zip']['rungun.nv'])
 report=dict(version='0.0.4',rom_sha256=sha(rom),translated=len(t.blocks),unsupported={hex(k):v for k,v in sorted(t.unsupported.items())},native_test=None)
 if args.native:
  cc=shutil.which('gcc') or shutil.which('clang'); exe=out/('bootstrap.exe' if os.name=='nt' else 'bootstrap');
  if not cc: raise RuntimeError('GCC ou Clang absent')
  subprocess.run([cc,'-std=c11','-Wall','-Wextra','-Werror','-O2','-I',str(P(__file__).resolve().parent),str(out/'bootstrap_generated.c'),'-o',str(exe)],check=True)
  run=subprocess.run([str(exe),str(out/'main_image.bin'),str(out/'eeprom.bin')],capture_output=True,text=True,timeout=20); (out/'native_trace.txt').write_text(run.stdout+run.stderr); report['native_test']=dict(exit_code=run.returncode,summary=next((line for line in run.stdout.splitlines() if line.startswith('STOP ')), ''))
 (out/'audit.json').write_text(json.dumps(report,indent=2)); print(json.dumps({k:v for k,v in report.items() if k!='unsupported'},indent=2))
if __name__=='__main__': main()
