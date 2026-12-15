#!/usr/bin/env python3
"""Conservative static CPU audit; no speculative runtime execution or interpreter."""
import argparse,json,re,subprocess,sys
from collections import deque
from pathlib import Path
from native_core_v057 import M68
from native_v079 import ServiceM68,extension,patch
from native_v097 import gameplay_extension
from native_v081 import sound_extension
ROOT=Path(__file__).resolve().parent
# ROM tables explicitly referenced by an indexed load and JMP/JSR (An).
# The 42-entry table includes three adjacent 14-entry groups; the last is
# referenced separately at 0x00bfa0. Exclude adjacent non-code parameter data.
TABLES=((0x24be,0x24ee,0x24bc),(0x3193e,0x31972,0x3104),(0x3315c,0x33204,0xbf70),(0x3391e,0x33942,0xf344),(0x33bea,0x33c12,0xfc66))
class RootM68(M68):
 """Record explicit seeds separately from speculative LEA-derived addresses."""
 def __init__(self,rom):super().__init__(rom);self.started=False;self.roots=set()
 def enqueue(self,p):
  if not self.started:self.roots.add(p)
  super().enqueue(p)
 def decode(self,p):self.started=True;return super().decode(p)

def reachable(blocks,roots):
 seen=set();todo=deque(roots)
 patterns=(r'goto L([0-9a-f]+)',r'bus_write\(a\[7\],0x([0-9a-f]+)u,4\)',r'enter_trap\(0x([0-9a-f]+)u\)',r'pc=0x([0-9a-f]+)u')
 while todo:
  p=todo.popleft()
  if p in seen:continue
  seen.add(p)
  if p in blocks:
   todo.extend(int(x,16) for pat in patterns for x in re.findall(pat,blocks[p]))
 return seen

class AuditedM68(ServiceM68):
 def enqueue(self,p):
  # LEA to this data table is not an executable edge. The old generic
  # translator speculatively queues LEA A0; avoid that false positive here.
  if p==0x33a52:return
  super().enqueue(p)

def m68_audit(rom):
 base=RootM68(rom);base.build(base.l(4));b,u,bt=extension(rom);g,gt=gameplay_extension(rom)
 old={**base.blocks,**b,**g};boundaries={**base.unsupported,**u}
 assert len(old)==48840 and len(boundaries)==196
 t=AuditedM68(rom);t.blocks=dict(old);t.unsupported=dict(boundaries)
 targets=[];tables=[]
 for lo,hi,site in TABLES:
  assert t.w(site)==0x4ed0 or t.w(site)==0x4e90
  assert t.w(site-10)==0x41f9 and t.l(site-8)==lo and t.w(site-4)==0x2070
  entries=[t.l(p) for p in range(lo,hi,4)]
  assert all(p%2==0 and 0x400<=p<0x31000 for p in entries)
  targets+=entries;tables.append({'start':hex(lo),'end_exclusive':hex(hi),'dispatch':hex(site),'entries':len(entries),'previously_missing':len(set(entries)-old.keys())})
  for p in entries:t.enqueue(p)
 t.build(t.l(4))
 assert all(t.blocks.get(p)==v for p,v in old.items())
 assert all(p in t.blocks for p in targets) and t.unsupported==boundaries
 added={p:v for p,v in t.blocks.items() if p not in old}
 # Record every remaining boundary and every register dispatch site. A static
 # boundary is not evidence that it is reachable during real gameplay.
 refs={p:[] for p in boundaries}
 for origin,code in t.blocks.items():
  for hit in re.findall(r'goto L([0-9a-f]+)',code):
   dest=int(hit,16)
   if dest in refs:refs[dest].append(hex(origin))
 report={'tables':tables,'entries':len(targets),'unique_targets':len(set(targets)), 'new_targets':len(set(targets)-old.keys()),'new_blocks':len(added),'translated':len(t.blocks),'remaining_boundaries':{hex(p):{'reason':v,'direct_references':refs[p]} for p,v in sorted(boundaries.items())},'register_dispatch_sites':[hex(p) for p,c in sorted(t.blocks.items()) if re.search(r'pc=a\[',c)],'coverage_complete':False}
 roots=base.roots|set(bt)|set(gt)|set(targets)
 reached=reachable(t.blocks,roots)
 report['static_graph']={'explicit_roots':len(roots),'reachable_translated':len(reached&t.blocks.keys()),'reached_boundaries':[hex(p) for p in sorted(reached&boundaries.keys())],'unknown_direct_targets':[hex(p) for p in sorted(reached-t.blocks.keys()-boundaries.keys())],'scope':'direct branches, direct calls and known return addresses, from explicit seeds; dynamic destinations not proved'}
 assert not report['static_graph']['reached_boundaries'] and not report['static_graph']['unknown_direct_targets']
 return added,report

def z80_audit(rom):
 z,_=sound_extension(rom);old=dict(z.blocks);assert len(old)==6011
 # 6cc5 CP 5 / RET NC; 6ccc LD BC,645a; 6cd4 JP (HL).
 assert rom[0x6cc5:0x6cc8]==bytes.fromhex('fe05d0') and rom[0x6ccc:0x6ccf]==bytes.fromhex('015a64') and rom[0x6cd4]==0xe9
 tables=((0x645a,range(5),0x6cd4),(0x1ab4,range(64),0x1ab3),(0x4552,(0,*range(0xee,0x100)),0x4abf))
 targets=[];report=[]
 for base,indices,site in tables:
  entries=[int.from_bytes(rom[base+2*i:base+2*i+2],'little') for i in indices]
  assert rom[site]==0xe9 and all(0<=p<0x8000 for p in entries)
  targets+=entries;report.append({'table':hex(base),'dispatch':hex(site),'entries':len(entries),'previously_missing':len(set(entries)-old.keys())})
  for p in entries:z.target(p)
 z.build();assert not z.unsupported and all(z.blocks.get(p)==v for p,v in old.items()) and all(p in z.blocks for p in targets)
 sites=[hex(p) for p,c in sorted(z.blocks.items()) if re.search(r'zpc=(?:zpair\(2\)|zix|ziy)',c)]
 return z,{'tables':report,'translated':len(z.blocks),'new_blocks':len(z.blocks)-len(old),'register_dispatch_sites':sites,'remaining_boundaries':{},'coverage_complete':False}

def apply(out):
 b,m=m68_audit((out/'main_image.bin').read_bytes());z,s=z80_audit((out/'z80_rom.bin').read_bytes())
 src=out/'combined_generated.c';source=src.read_text();assert all(f'L{p:06x}:' not in source for p in b)
 source=patch(source,b,{})
 begin=source.index('static void zstep(void){switch(zpc){');marker='default:zstop("untranslated target");}}';end=source.index(marker,begin)+len(marker)
 prior=source[begin:end];replacement=z.step_source().rstrip()
 old=dict(re.findall(r'^case (0x[0-9a-f]+): (.*)$',prior,re.M));new=dict(re.findall(r'^case (0x[0-9a-f]+): (.*)$',replacement,re.M));assert len(old)==6011 and len(new)==6042 and all(new.get(k)==v for k,v in old.items())
 source=source[:begin]+prior.replace(marker,''.join(f'case {k}: {v}\n' for k,v in new.items() if k not in old)+marker)+source[end:]
 src.write_text(source,encoding='utf-8',newline='\n')
 a=out/'audit.json';r=json.loads(a.read_text());r.update(version='0.0.98',m68_translated=m['translated'],z80_translated=s['translated'],cpu_audit={'m68':m,'z80':s,'interpreter_fallback':False});a.write_text(json.dumps(r,indent=2)+'\n')
 print(f"CPU AUDIT M68 +{m['new_blocks']} => {m['translated']}; Z80 +{s['new_blocks']} => {s['translated']}",flush=True)
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--roms',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args();out=a.out.resolve()
 subprocess.run([sys.executable,str(ROOT/'native_v097.py'),'--roms',str(a.roms.resolve()),'--out',str(out)],check=True);apply(out)
