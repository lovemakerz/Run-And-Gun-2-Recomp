#!/usr/bin/env python3
"""Static cooperative bootstrap, approximate scheduling, no opcode interpreter."""
import argparse, pathlib, subprocess, shutil, json, os, re
from audit import read_archives,main_image,sha
from adapted68000 import M68 as MBase
from native_v004 import Unsupported
from native_v007 import Z80 as ZBase
P=pathlib.Path
class M68(MBase):
 def decode(self,p):
  op=self.w(p)
  if op>>12 in (8,12) and (op>>6)&7 in (4,5,6) and op&63==57:
   n=1<<(((op>>6)&7)-4);reg=(op>>9)&7;addr=self.l(p+2);oper='|' if op>>12==8 else '&'
   return f'{{uint32_t addr=0x{addr:08x}u;tmp=bus_read(addr,{n});tmp=tmp{oper}d[{reg}];nz(tmp,{n});bus_write(addr,tmp,{n});}} goto {self.label(p+6)};'
  if op&0xf1f8==0xc1e8:
   reg=(op>>9)&7;base=op&7;disp=self.s(p+2)
   return f'muls_word({reg},bus_read(a[{base}]+(uint32_t)(int32_t)({disp}),2)); goto {self.label(p+4)};'
  if op&0xf1ff==0x81fc:
   reg=(op>>9)&7;source=self.w(p+2)
   return f'divs_word({reg},0x{source:04x}u); goto {self.label(p+4)};'
  if op&0xf1f8==0xc108:
   return f'abcd_predec({(op>>9)&7},{op&7}); goto {self.label(p+2)};'
  if op>>12 in (8,12) and (op>>6)&7 in (4,5,6) and (op>>3)&7==5:
   n=1<<(((op>>6)&7)-4);reg=(op>>9)&7;base=op&7;disp=self.s(p+2);oper='|' if op>>12==8 else '&'
   return f'{{uint32_t addr=a[{base}]+(uint32_t)(int32_t)({disp});tmp=bus_read(addr,{n});tmp=tmp{oper}d[{reg}];nz(tmp,{n});bus_write(addr,tmp,{n});}} goto {self.label(p+4)};'
  if op>>12 in (9,13) and (op>>6)&7 in (4,5,6) and (op>>3)&7==2:
   n=1<<(((op>>6)&7)-4);reg=(op>>9)&7;base=op&7;expr=f'alu_sub(tmp,d[{reg}],{n},1)' if op>>12==9 else f'alu_add(tmp,d[{reg}],{n})'
   return f'{{uint32_t addr=a[{base}];tmp=bus_read(addr,{n});tmp={expr};bus_write(addr,tmp,{n});}} goto {self.label(p+2)};'
  if op&0xf1f8==0x81c0:
   reg=(op>>9)&7;source=op&7
   return f'divs_word({reg},d[{source}]); goto {self.label(p+2)};'
  if op&0xf1ff==0x81f9:
   reg=(op>>9)&7;addr=self.l(p+2)
   return f'divs_word({reg},bus_read(0x{addr:08x}u,2)); goto {self.label(p+6)};'
  if op&0xf13f==0xb139 and (op>>6)&3!=3:
   reg=(op>>9)&7;n=1<<((op>>6)&3);addr=self.l(p+2)
   return f'eor_mem({reg},0x{addr:08x}u,{n}); goto {self.label(p+6)};'
  if op&0xfff8 in (0x4880,0x48c0):
   return f'ext_signed({op&7},{4 if op&0x40 else 2}); goto {self.label(p+2)};'
  if op&0xfff8==0x4800:
   reg=op&7;return f'd[{reg}]=(d[{reg}]&0xffffff00u)|sbcd_byte(0,d[{reg}]); goto {self.label(p+2)};'
  if op&0xf1f8 in (0x80e8,0xc0e8):
   reg=(op>>9)&7;base=op&7;disp=self.s(p+2)
   return f'muldiv({reg},bus_read(a[{base}]+(uint32_t)(int32_t)({disp}),2),{int(op&0xf1f8==0x80e8)}); goto {self.label(p+4)};'
  if op&0xf1f8==0x8100:
   reg=(op>>9)&7;src=op&7
   return f'd[{reg}]=(d[{reg}]&0xffffff00u)|sbcd_byte(d[{reg}],d[{src}]); goto {self.label(p+2)};'
  if op&0xf138==0x0108:
   reg=(op>>9)&7;base=op&7;n=4 if op&0x40 else 2;store=bool(op&0x80);disp=self.s(p+2)
   return f'movep({reg},a[{base}]+(uint32_t)(int32_t)({disp}),{n},{int(store)}); goto {self.label(p+4)};'
  if op>>12 in (9,13) and (op>>6)&7 in (4,5,6) and (op>>3)&7==5:
   n=1<<(((op>>6)&7)-4);reg=(op>>9)&7;base=op&7;disp=self.s(p+2);expr=f'alu_sub(tmp,d[{reg}],{n},1)' if op>>12==9 else f'alu_add(tmp,d[{reg}],{n})'
   return f'{{uint32_t addr=a[{base}]+(uint32_t)(int32_t)({disp});tmp=bus_read(addr,{n});tmp={expr};bus_write(addr,tmp,{n});}} goto {self.label(p+4)};'
  if op&0xf1f8==0xc100:
   reg=(op>>9)&7;src=op&7
   return f'd[{reg}]=(d[{reg}]&0xffffff00u)|abcd_byte(d[{reg}],d[{src}]); goto {self.label(p+2)};'
  if op&0xf1f8 in (0xc0f0,0x80f0):
   reg=(op>>9)&7;base=op&7;ext=self.w(p+2)
   if ext&0x700:raise Unsupported('non-68000 index extension')
   idx=(ext>>12)&7;typ='a' if ext&0x8000 else 'd';disp=ext&255;disp=disp if disp<128 else disp-256
   index=f'{typ}[{idx}]' if ext&0x800 else f'(uint32_t)(int32_t)(int16_t){typ}[{idx}]'
   return f'muldiv({reg},bus_read(a[{base}]+{index}+(uint32_t)(int32_t)({disp}),2),{int(op&0xf1f8==0x80f0)}); goto {self.label(p+4)};'
  if op&0xf1ff in (0x80f9,0xc0f9):
   reg=(op>>9)&7;addr=self.l(p+2)
   return f'muldiv({reg},bus_read(0x{addr:08x}u,2),{int(op&0xf1ff==0x80f9)}); goto {self.label(p+6)};'
  if op&0xf1ff==0xc1fc:
   reg=(op>>9)&7;source=self.w(p+2)
   return f'muls_word({reg},0x{source:04x}u); goto {self.label(p+4)};'
  if op&0xf1ff==0xc1f9:
   reg=(op>>9)&7;addr=self.l(p+2)
   return f'muls_word({reg},bus_read(0x{addr:08x}u,2)); goto {self.label(p+6)};'
  if op&0xf1f8==0xc1c0:
   reg=(op>>9)&7;src=op&7
   return f'muls_word({reg},d[{src}]); goto {self.label(p+2)};'
  if op>>12 in (9,13) and (op>>6)&7 in (4,5,6) and op&63==57:
   n=1<<(((op>>6)&7)-4);reg=(op>>9)&7;addr=self.l(p+2);expr=f'alu_sub(tmp,d[{reg}],{n},1)' if op>>12==9 else f'alu_add(tmp,d[{reg}],{n})'
   return f'tmp=bus_read(0x{addr:08x}u,{n}); tmp={expr}; bus_write(0x{addr:08x}u,tmp,{n}); goto {self.label(p+6)};'
  if op==0x46fc:return f'require_supervisor(); set_sr(0x{self.w(p+2):04x}u); goto {self.label(p+4)};'
  if op&0xfff0==0x4e60:return f'move_usp({op&7},{(op>>3)&1}); goto {self.label(p+2)};'
  if op==0x4e73:return 'pc=rte(); goto dispatch;'
  if op==0x4e77:return 'sr=(sr&~31u)|(bus_read(a[7],2)&31u); a[7]+=2; pc=bus_read(a[7],4); a[7]+=4; goto dispatch;'
  if op in (0x003c,0x023c,0x0a3c):
   oper={0x003c:'|',0x023c:'&',0x0a3c:'^'}[op];return f'sr=(sr&~31u)|((sr {oper} 0x{self.w(p+2):04x}u)&31u); goto {self.label(p+4)};'
  if op&0xfff0==0x4e40:
   vector=32+(op&15);target=self.l(vector*4)
   if not target:raise Unsupported('uninitialised TRAP vector')
   self.enqueue(p+2);return f'enter_trap(0x{p+2:x}u); goto {self.label(target)};'
  if op&0xf1f8 in (0xc140,0xc148,0xc188):
   x='a' if op&0xf1f8==0xc148 else 'd';y='d' if op&0xf1f8==0xc140 else 'a';i=(op>>9)&7;j=op&7
   return f'tmp={x}[{i}]; {x}[{i}]={y}[{j}]; {y}[{j}]=tmp; goto {self.label(p+2)};'
  if op&0xf138==0xb100 and (op>>6)&3!=3:
   n=1<<((op>>6)&3);src=(op>>9)&7;dst=op&7
   return f'tmp=d[{dst}]^d[{src}]; d[{dst}]=(d[{dst}]&~mask({n}))|(tmp&mask({n})); nz(tmp,{n}); goto {self.label(p+2)};' 
  if op&0xfff8==0x4e90:
   self.enqueue(p+2);return f'pc=a[{op&7}]; a[7]-=4; bus_write(a[7],0x{p+2:x}u,4); goto dispatch;'
  if op&0xfbff==0x48f9 or op&0xfbff==0x48b9:
   n=4 if op&0x40 else 2;load=bool(op&0x400);return f'movem(0,2,{int(load)},{n},0x{self.w(p+2):04x}u,0x{self.l(p+4):08x}u); goto {self.label(p+8)};'
  return super().decode(p)
 def build(self,start,limit=165000):
  # V056 real match: verified callback pointer in original ROM at $34416.
  assert self.l(0x34412)==0x1891a and self.l(0x34416)==0x18a0c
  assert self.w(0x18a0c)==0x342d
  self.enqueue(0x18a0c)
  # V055 real match: LEA $01FB48,A3 at $01F7B6/$01F7C6.
  assert self.w(0x1f7b6)==0x47f9 and self.l(0x1f7b8)==0x1fb48
  assert self.w(0x1f7c6)==0x47f9 and self.l(0x1f7c8)==0x1fb48
  self.enqueue(0x1fb48)
  for pos in range(0x231574,0x23157c,4):self.enqueue(self.l(pos)) # V100 observed two-entry post-match callback table
  for pos in range(0x231548,0x231558,4):self.enqueue(self.l(pos)) # V100 post-match high ROM callback table; ends before word data
  for pos in range(0x3b52a,0x3b5be,4):self.enqueue(self.l(pos)) # V100 post-match callback tables; ends at text data
  for pos in range(0x39e34,0x39e88,4):self.enqueue(self.l(pos)) # V100 observed halftime callback table and two adjacent subtables referenced at 0x299c8 and 0x299d2
  for pos in range(0x34040,0x34064,4):self.enqueue(self.l(pos)) # V100 nine-entry callback table, state byte indexed, entry 8 is an RTS
  for pos in range(0x321aa,0x321ba,4):self.enqueue(self.l(pos)) # V038 verified four-entry dispatch table
  for pos in range(0x1f926,0x1f946,4):self.enqueue(self.l(pos)) # V038 verified dispatch table
  for lo,hi in ((0x31ae4,0x31b18),(0x31ed2,0x31ef2),(0x3a110,0x3a130)):
   for pos in range(lo,hi,4):self.enqueue(self.l(pos)) # V036 second pass observed tables
  for lo,hi in ((0x39544,0x395b4),(0x3b75a,0x3b78a),(0x39ea8,0x39eb0)):
   for pos in range(lo,hi,4):self.enqueue(self.l(pos)) # V036 observed ROM dispatch tables
  for lo,hi in ((0x31ab0,0x31ae4),(0x32f58,0x32f90)):
   for pos in range(lo,hi,4):self.enqueue(self.l(pos)) # V035 observed ROM dispatch tables
  for lo,hi in ((0x24be,0x24e6),(0x32ed4,0x32f48)):
   for pos in range(lo,hi,4):self.enqueue(self.l(pos)) # V034 ROM dispatch tables
  for p in range(0x33f76,0x33fe2,4):self.enqueue(self.l(p)) # V033 period dispatch table
  for a,b in ((0x26cc,0x2708),(0x342ae,0x34312),(0x35224,0x35244)):
   for p in range(a,b,4):self.enqueue(self.l(p)) # V032 period transition tables
  self.enqueue(0x195cc) # verified immediate callback at 0x19ea
  for p in range(0x351fc,0x3521c,4):self.enqueue(self.l(p)) # V032 object dispatch table
  for a,b in ((0x3461a,0x3463e),(0x1d96a,0x1d9a6)):
   for p in range(a,b,4):self.enqueue(self.l(p)) # V032 verified code-pointer entries
  for p in range(0x14d38,0x14d58,4):self.enqueue(self.l(p)) # V100 observed dispatch table
  for a,b in ((0x34f4e,0x34f6a),(0x33ea8,0x33ed8),(0x3583c,0x3587c)):
   for p in range(a,b,4):self.enqueue(self.l(p)) # V029 observed ROM tables
  for a,b in ((0x35650,0x356cc),(0x3a3d0,0x3a3fc)):
   for p in range(a,b,4):self.enqueue(self.l(p)) # V028 observed adjacent ROM dispatch tables
  for a,b in ((0x31d2c,0x31d64),(0x3436e,0x343c6),(0x356cc,0x35798)):
   for p in range(a,b,4):self.enqueue(self.l(p)) # V100 observed dispatch tables
  for a,b in ((0x1a926,0x1a93a),(0x1a9d6,0x1a9ee),(0x18852,0x1888a)):
   for p in range(a,b,4):self.enqueue(self.l(p)) # V026 observed dispatch tables
  for a,b in ((0x3455a,0x345fa),(0x34f72,0x3500a)):
   for p in range(a,b,4):self.enqueue(self.l(p)) # second V025 observed pointer tables
  self.enqueue(0x1b806) # ROM immediate callback at 0x1b7f8
  for p in range(0x34482,0x3453a,4):self.enqueue(self.l(p)) # contiguous code-pointer table; ends before non-pointer data
  self.enqueue(0x1918a) # observed V024 idle callback, ROM immediate at 0x1911c
  for p in range(0x35120,0x35130,4):self.enqueue(self.l(p)) # four code pointers before data
  for a,b in ((0x38dd2,0x38dde),(0x1888a,0x1891a)):
   for p in range(a,b,4):self.enqueue(self.l(p)) # observed V023 targets; code pointers only
  for p in range(0x35bbc,0x35bdc,4):self.enqueue(self.l(p)) # V022 attract dispatch table
  for a,b in ((0x33df2,0x33e1e),(0x38e8e,0x38e9a),(0x357a0,0x357fc)):
   for p in range(a,b,4):self.enqueue(self.l(p))
  for a,b in ((0x231436,0x231466),(0x33650,0x33680),(0x33698,0x336d8)):
   for p in range(a,b,4):self.enqueue(self.l(p))
  for a,b in ((0x3b3ee,0x3b41a),(0x35090,0x35118),(0x35294,0x352d0)):
   for p in range(a,b,4):self.enqueue(self.l(p))
  self.enqueue(0x203eb8) # observed V020 player target
  self.enqueue(0x022bb0) # observed V020 demo target
  self.enqueue(0x00eaa8) # observed V018 credit target
  for p in range(0x33836,0x3385e,4):self.enqueue(self.l(p)) # adjacent verified menu dispatch pointers
  for p in range(0x16dd4,0x16de0,4):self.enqueue(self.l(p)) # explicit three-entry jump table
  self.enqueue(0x016e28) # observed V018 attract target
  for p in range(0x34426,0x34466,4):self.enqueue(self.l(p)) # observed attract-mode object routine table
  self.enqueue(self.l(29*4))
  for p in range(0x32c72,0x32cd2,4):self.enqueue(self.l(p)) # observed credit menu table containing 009456
  for p in range(0x329ce,0x32a32,4):self.enqueue(self.l(p)) # ROM menu/attract dispatch table confirmed by V017 and V018 runs
  for p in range(0x327fa,0x3282e,4):self.enqueue(self.l(p)) # observed credit dispatch table
  for p in range(0x31646,0x3165a,4):self.enqueue(self.l(p)) # credit-triggered ROM dispatch table
  for p in range(0x26b4,0x26cc,4):self.enqueue(self.l(p)) # observed menu dispatch table
  for p in range(0x317c6,0x317de,4):self.enqueue(self.l(p)) # observed attract-mode dispatch table
  self.enqueue(0x81d4) # observed indirect attract routine
  self.enqueue(0x8192) # observed attract-mode continuation
  self.enqueue(0x00314e) # observed V015 indirect target
  for p in range(0x2300a8,0x2300cc,4):self.enqueue(self.l(p)) # confirmed consecutive ROM routine pointers
  for p in range(0x317aa,0x317c6,4):self.enqueue(self.l(p)) # confirmed consecutive ROM dispatch entries
  # ROM dispatch table containing the observed 0x002cb0 target.
  for p in range(0x3176e,0x317aa,4):self.enqueue(self.l(p))
  # ROM table surrounding observed 0x014ed8 target.
  for p in range(0x340b4,0x34150,4):self.enqueue(self.l(p))
  # The actual program's indirect JSR at 0xae6 uses the table at 0xc4a.
  for p in range(0xc4a,0xca2,4):self.enqueue(self.l(p))
  self.enqueue(0x206ea6) # observed V013 indirect target
  self.enqueue(0x206ebc) # observed V013 indirect target
  # Contiguous ROM pointer tables surrounding observed indirect calls.
  for p in range(0x3b336,0x3b34e,4):self.enqueue(self.l(p))
  for p in range(0x3b366,0x3b3ae,4):self.enqueue(self.l(p))
  for p in range(0x3a308,0x3a3d0,4):self.enqueue(self.l(p))
  self.enqueue(0x02d218) # observed V013 indirect target
  self.enqueue(0x03b260) # observed V013 indirect target
  self.enqueue(0x206d5c) # observed V013 indirect target
  self.enqueue(0x206f2a) # observed V013 indirect target
  self.enqueue(0x206f60) # observed V013 indirect target
  for p in range(0x2318e8,0x23190c,4):self.enqueue(self.l(p))
  self.enqueue(0x02d2a4) # observed V013 indirect target
  self.enqueue(0x02d302) # observed V013 indirect target
  self.enqueue(0x02d3b2) # observed V013 indirect target
  self.enqueue(0x02d48a) # observed V013 indirect target
  self.enqueue(0x02d55a) # observed V012 indirect target
  self.enqueue(0x2072f6) # observed V013 indirect target
  self.enqueue(0x02d5f8) # observed V013 indirect target
  self.enqueue(0x02d4de) # observed V012 indirect target
  self.enqueue(0x02cf06) # observed V010 target
  self.enqueue(0x02cf2e) # observed table entry
  self.enqueue(0x206e7a) # observed indirect routine
  self.enqueue(0x02cf92) # observed indirect routine
  for p in range(0x3b210,0x3b22c,4):self.enqueue(self.l(p))
  for p in range(0x3b1c4,0x3b210,4):self.enqueue(self.l(p))
  self.enqueue(0x2410) # observed indirect routine
  self.enqueue(self.l(0x31772)) # observed second entry
  self.enqueue(self.l(0x3176e)) # observed first entry of ROM jump table
  self.enqueue(0x002bee) # observed V010 indirect target
  self.enqueue(0x02ad2a) # observed V009 indirect target
  for p in (0x3a19e,0x3a1a2):self.enqueue(self.l(p)) # two-entry ROM jump table
  self.enqueue(0x2486) # observed indirect routine during V009
  for p in range(0x31662,0x3166e,4):self.enqueue(self.l(p))
  text=super().build(start,limit)
  return re.sub(r'(L[0-9a-f]+: )tick\((0x[0-9a-f]+u)\);',r'\1if(irq5_ready()){pc=enter_irq5(\2);goto dispatch;} tick(\2);',text)
class Z80(ZBase):
 def __init__(self,rom):
  super().__init__(rom); self.target(0x6c59) # observed dynamic target during V009 IRQ
  self.target(0x6c71) # observed credit sound command
  self.target(0x6c5e) # observed V011 Z80 target
  self.target(0x6c11) # observed V011 Z80 target
  for p in range(0x473c,0x474a,2):self.target(int.from_bytes(rom[p:p+2],"little")) # V033 observed audio dispatch entries
  self.target(0x1a38) # observed V011 Z80 target
  for i in range(64):self.target(int.from_bytes(rom[0x1ab4+2*i:0x1ab6+2*i],"little")) # C0-FF sound sequence command table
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
  if op==0xd9:return f'zexx(); goto {self.target(p+1)};'
  if op==0xed and r[q]&0xc7==0x42:
   pair=(r[q]>>4)&3;sub=not bool(r[q]&8)
   return f'{{uint32_t x=zpair(2),y=zpair({pair}),c=zf&1u;uint32_t full=x {"-" if sub else "+"} y {"-" if sub else "+"} c;uint16_t v=(uint16_t)full;zf=((v>>8)&0xa8)|(v==0?0x40:0)|(((x^y^v)&0x1000)?16:0)|((({"" if sub else "~"}(x^y))&(x^v)&0x8000)?4:0)|{2 if sub else 0}|((full>>16)&1);zsetpair(2,v);}} goto {self.target(p+2)};'
  if op in (0xdd,0xfd) and r[q] in (0xe5,0xe1,0xe9):
   idx='zix' if op==0xdd else 'ziy';ext=r[q]
   if ext==0xe9:return f'zpc={idx}; goto dispatch;'
   body=f'zpush({idx});' if ext==0xe5 else f'{idx}=zpop();'
   return body+f' goto {self.target(p+2)};'
  if op==0x2f:return f'zr[7]=(uint8_t)~zr[7]; zf=(zf&0xc5)|(zr[7]&0x28)|0x12; goto {self.target(p+1)};'
  if op in (0xc6,0xce,0xd6,0xde):
   k=(op>>3)&3
   return f'zr[7]=zaddsub(zr[7],0x{r[q]:02x},{int(k>=2)},{"zf&1" if k&1 else "0"}); goto {self.target(p+2)};'
  if op in (0x07,0x0f,0x17,0x1f):
   k=(op>>3)&3
   return f'{{uint8_t old=zf; zrotate(7,{k}); zf=(old&0xc4)|(zr[7]&0x28)|(zf&1);}} goto {self.target(p+1)};'
  if op==0xed and r[q]&0xc7==0x43:
   ext=r[q];pair=(ext>>4)&3;addr=r[q+1]|r[q+2]<<8;nextaddr=(addr+1)&65535
   body=(f'{{uint16_t v=zread(0x{addr:04x});v|=(uint16_t)zread(0x{nextaddr:04x})<<8;zsetpair({pair},v);}}' if ext&8 else f'{{uint16_t v=zpair({pair});zwrite(0x{addr:04x},v&255);zwrite(0x{nextaddr:04x},v>>8);}}')
   return body+f' goto {self.target(p+4)};'
  if op==0xed and r[q]==0xa0:return f'zldir_once(); goto {self.target(p+2)};'
  if op in (0xdd,0xfd) and r[q] in (0x34,0x35,0x36,0xcb) or op in (0xdd,0xfd) and (r[q]&0xc7==0x46 and r[q]!=0x76 or 0x70<=r[q]<=0x77 and r[q]!=0x76 or 0x86<=r[q]<=0xbe and r[q]&7==6):
   idx='zix' if op==0xdd else 'ziy'; ext=r[q]; disp=r[q+1]; disp=disp if disp<128 else disp-256; a=f'(uint16_t)({idx}+({disp}))'; end=p+3
   if ext==0xcb:
    x=r[q+2]; k=x>>6; bit=(x>>3)&7
    if k==1:body=f'{{uint16_t ad={a};uint8_t v=zread(ad);unsigned yes=v&(1u<<{bit});zf=(zf&1)|16|((ad>>8)&0x28)|(yes?0:0x44)|((yes&&{bit}==7)?128:0);}}'
    elif k in (2,3):
     dst=x&7; copy=f'zr[{dst}]=v;' if dst!=6 else ''; oper='&~' if k==2 else '|'
     body=f'{{uint16_t ad={a};uint8_t v=zread(ad) {oper} (1u<<{bit}); zwrite(ad,v);{copy}}}'
    else:raise ValueError('indexed CB rotate/shift not modelled')
    end+=1
   elif ext in (0x34,0x35):body=f'{{uint16_t ad={a};uint8_t v=zread(ad),c=zf&1;v=zaddsub(v,1,{ext&1},0);zf=(zf&~1u)|c;zwrite(ad,v);}}'
   elif ext==0x36:body=f'zwrite({a},0x{r[q+2]:02x});';end+=1
   elif 0x70<=ext<=0x77:body=f'zwrite({a},zr[{ext&7}]);'
   elif ext&0xc7==0x46:body=f'zr[{(ext>>3)&7}]=zread({a});'
   else:
    k=(ext>>3)&7;v=f'zread({a})';body=f'zlogic({v},{k-4});' if 4<=k<=6 else (f'{{uint8_t operand={v};(void)zaddsub(zr[7],operand,1,0);zf=(zf&~0x28u)|(operand&0x28);}}' if k==7 else f'zr[7]=zaddsub(zr[7],{v},{int(k>=2)},{"zf&1" if k&1 else "0"});')
   return body+f' goto {self.target(end)};'
  if op in (0xdd,0xfd) and r[q]&0xcf==0x09:
   idx='zix' if op==0xdd else 'ziy'; pair=(r[q]>>4)&3; v=idx if pair==2 else f'zpair({pair})'
   return f'{{unsigned x={idx},y={v},n=x+y;zf=(zf&0xc4)|((n>>8)&0x28)|(((x^y^n)&0x1000)?16:0)|((n>>16)&1);{idx}=(uint16_t)n;}} goto {self.target(p+2)};'
  if op==0xcb and r[q]<0x40 and (r[q]>>3)&7!=6:
   k=(r[q]>>3)&7;dst=r[q]&7
   return f'zrotate({dst},{k}); goto {self.target(p+2)};'
  if op in (0xdd,0xfd) and r[q]==0x21:
   idx='zix' if op==0xdd else 'ziy'; val=r[q+1]|r[q+2]<<8
   return f'{idx}=0x{val:04x}; goto {self.target(p+4)};'
  if op&0xc7==0xc4:
   dest=r[q]|r[q+1]<<8;q+=2
   return f'if(zcond({(op>>3)&7})) {{zpush(0x{q:04x}); goto {self.target(dest)};}} goto {self.target(q)};'
  return super().decode(p)
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--roms',type=P,default=P(__file__).parent/'roms');ap.add_argument('--out',type=P);ap.add_argument('--native',action='store_true');ap.add_argument('--cc');ap.add_argument('--play-test',action='store_true');ap.add_argument('--late-input',action='store_true');ap.add_argument('--continue-test',action='store_true');ap.add_argument('--multi-period-test',action='store_true');ap.add_argument('--final-period-test',action='store_true');ap.add_argument("--input-mask",type=lambda x:int(x,0),choices=[1,2,4,8,16,32,64]);args=ap.parse_args();
 if args.final_period_test and not args.multi_period_test:ap.error("--final-period-test requires --multi-period-test")
 if args.multi_period_test and not args.continue_test:ap.error("--multi-period-test requires --continue-test")
 if args.continue_test and not (args.play_test and args.late_input):ap.error("--continue-test requires --play-test --late-input")
 if args.input_mask is not None and (not args.play_test or args.late_input):ap.error("--input-mask requires --play-test without --late-input")
 out=(args.out or P(__file__).parent/("resultats_v049_credit" if args.play_test else "resultats_v049")).resolve();out.mkdir(parents=True,exist_ok=True)
 _,allrom=read_archives(args.roms);r=allrom['rungun.zip'];m=main_image(r);z=r['247a05'];t=M68(m);zt=Z80(z);zs=zt.step_source();ms=t.build(t.l(4)).replace('#include "runtime.h"','#include "runtime_v046.h"\n'+zs).replace('if(argc!=3 || !load_rom(argv[1]) || !ee_load(&eeprom,argv[2]))','if(argc!=9 || !load_rom(argv[1]) || !ee_load(&eeprom,argv[2]) || !load_audio(argv[3],argv[4]))')
 ms=ms.replace('return 2;\n','return 2;\n watch_init(); probe_init(); pcm_progress_init(); replay_diag=getenv("RUNGUN_REPLAY_DIAG")!=NULL; input_final_period=getenv("RUNGUN_INPUT_FINAL_PERIOD")!=NULL; input_multi_period=getenv("RUNGUN_INPUT_MULTI_PERIOD")!=NULL; input_continue=getenv("RUNGUN_INPUT_CONTINUE")!=NULL; input_demo=getenv("RUNGUN_INPUT_DEMO")!=NULL; input_late=getenv("RUNGUN_INPUT_LATE")!=NULL; input_isolated=getenv("RUNGUN_INPUT_MASK")!=NULL; if(input_isolated) input_isolated_mask=(unsigned)strtoul(getenv("RUNGUN_INPUT_MASK"),NULL,0); palette_path=argv[5]; video_path=argv[6]; checkpoint_video_path=argv[7]; intro_video_path=argv[8];\n if(!live_start()) return 2;\n',1)
 (out/'combined_generated.c').write_text(ms);(out/'main_image.bin').write_bytes(m);(out/'eeprom.bin').write_bytes(r['rungun.nv']);(out/'z80_rom.bin').write_bytes(z);(out/'samples.bin').write_bytes(r['247-a06']+r['247-a07'])
 report=dict(version='0.0.57',m68_translated=len(t.blocks),z80_translated=len(zt.blocks),m68_unsupported={hex(k):v for k,v in sorted(t.unsupported.items())},z80_unsupported={hex(k):v for k,v in sorted(zt.unsupported.items())},input_demo=args.play_test,late_input=args.late_input,input_mask=args.input_mask,continue_test=args.continue_test,multi_period_test=args.multi_period_test,final_period_test=args.final_period_test,timing='approximate 1 Z80 instruction per 2 M68K instructions; timer advances 4 estimated T-states per Z80 slot; video 4 estimated main cycles per instruction, 1024 cycles per line, 264 lines; no cycle-accurate timing')
 if args.native:
  for old in out.glob('video_state.bin.ram[0-9][0-9][0-9][0-9]'):old.unlink()
  for old in out.glob('video_state.bin.frame[0-9]*'):old.unlink()
  for old in out.glob('frame[0-9]*'):
   if old.is_dir():
    for name in ('composite.png','projected_terrain.png','projected_sprites.png','projected_text.png'):(old/name).unlink(missing_ok=True)
  for name in ('palette.ppm','palette.png','video_state.bin','video_checkpoint.bin','video_intro.bin','ttl.png','ttl_checkpoint.png','terrain_rom_atlas.png','sprite_rom_atlas.png','terrain_bank0.png','terrain_bank1.png'):(out/name).unlink(missing_ok=True)
  cc=args.cc or shutil.which('gcc') or shutil.which('clang');exe=out/('combined.exe' if os.name=='nt' else 'combined');subprocess.run([cc,'-std=c11','-Wall','-Wextra','-Werror','-O0','-I',str(P(__file__).resolve().parent),str(out/'combined_generated.c'),'-o',str(exe)],check=True);run=subprocess.run([str(exe),*[str(out/f) for f in ('main_image.bin','eeprom.bin','z80_rom.bin','samples.bin','palette.ppm','video_state.bin','video_checkpoint.bin','video_intro.bin')]],capture_output=True,text=True,timeout=1200,env={**{k:v for k,v in os.environ.items() if k not in ("RUNGUN_INPUT_DEMO","RUNGUN_INPUT_LATE","RUNGUN_INPUT_MASK","RUNGUN_INPUT_CONTINUE","RUNGUN_INPUT_MULTI_PERIOD","RUNGUN_INPUT_FINAL_PERIOD")},**({"RUNGUN_INPUT_FINAL_PERIOD":"1"} if args.final_period_test else {}),**({"RUNGUN_INPUT_MULTI_PERIOD":"1"} if args.multi_period_test else {}),**({"RUNGUN_INPUT_CONTINUE":"1"} if args.continue_test else {}),**({"RUNGUN_INPUT_DEMO":"1"} if args.play_test else {}),**({"RUNGUN_INPUT_LATE":"1"} if args.late_input else {}),**({"RUNGUN_INPUT_MASK":str(args.input_mask)} if args.input_mask is not None else {})});(out/'combined_trace.txt').write_text(run.stdout+run.stderr);report['exit_code']=run.returncode;report['summary']=[l for l in run.stdout.splitlines() if l.startswith(('STOP ','Z80_STOP','SYNC ','PCM ','MAIN_SOUND','IRQ ','M68_IRQ','VIDEO ','DMA ','INPUT ','Z80_ROM_WRITE'))]
 if args.native and (out/'palette.ppm').is_file():
  from palette_preview import convert
  convert(out/'palette.ppm',out/'palette.png')
  from graphics_v011 import render_extended, render_ttl
  render=render_ttl
  report['video_preview']=render(out/'video_state.bin',r['247-a12'],out/'ttl.png')
  report['graphics']=render_extended(out/'video_state.bin',r,out)
  from graphics_v012 import compose
  report['composite']=compose(out/'video_state.bin',r,out)
  if (out/'video_intro.bin').is_file():
   intro=out/'intro';intro.mkdir(exist_ok=True)
   report['intro_composite']=compose(out/'video_intro.bin',r,intro)
  report['frames']={}
  for snapshot in sorted(out.glob('video_state.bin.frame[0-9]*'),key=lambda p:int(p.suffix[6:])):
   frame=out/snapshot.suffix[1:];frame.mkdir(exist_ok=True)
   report['frames'][frame.name]=compose(snapshot,r,frame)
  if (out/'video_checkpoint.bin').is_file():report['video_checkpoint']=render(out/'video_checkpoint.bin',r['247-a12'],out/'ttl_checkpoint.png')
 (out/'audit.json').write_text(json.dumps(report,indent=2));print(json.dumps({k:v for k,v in report.items() if k not in ('z80_unsupported','m68_unsupported')},indent=2))
if __name__=='__main__':main()
