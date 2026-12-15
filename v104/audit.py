#!/usr/bin/env python3
"""Read-only ROM audit and limited static native bootstrap probe. No emulator."""
import argparse, hashlib, json, struct, zipfile, pathlib, subprocess, shutil
P=pathlib.Path
EXPECTED={
 'rungun.zip':dict(x.split(':') for x in '247-a06:b8b2a67e 247-a07:0108142d 247-a08:3e315eef 247-a09:5ca7bc06 247-a10:a5ccd243 247-a11:c3f60854 247-a12:57a8d26e 247a05:64e85430 247a13:c5a8ef29 247b01.23n:2d774f27 247b02.21n:d088c9de 247eaa03.bin:f5c91ec0 247eaa04.bin:0e62471f rungun.nv:7bbf0e3c'.split()),
 'rungun2.zip':dict(x.split(':') for x in '505a04.31r:11a73f01 505a05.29r:5da5d695 505a06.9m:920013f1 505a07.7m:5641c603 505a08.25m:442ed3ec 505a09.25r:3e1d5a15 505a10.23m:fc315ee0 505a11.23r:75c13df0 505a12.21m:421d5034 505a13.21r:e60c5191 505a14.14m:356a75b0 505a15.18r:d9ab1e6c 505a16.16m:ca9c2193 505a17.16r:8176f2f5 505a18.18m:c12bacfe 505a19.14r:ffde4f17 505a20.11m:a6a300fb 505a21.11r:03fda175 505a22.9r:c2b67a9d 505a23.7r:67f03445 505a24.22h:70e906da 505uaa02.31b:cfca23f7 505uaa03.27b:ad7f9ded'.split()),
 'konamigx.zip':{'300a01.34k':'d5fa95f5'}}
def sha(x): return hashlib.sha256(x).hexdigest()
def read_archives(folder,names=('rungun.zip',)):
 report={}; data={}
 for name in names:
  expected=EXPECTED[name]
  p=folder/name
  with zipfile.ZipFile(p) as z:
   assert z.testzip() is None, name+' CRC archive invalide'
   assert len(z.infolist())==len(expected) and set(z.namelist())==set(expected),name+' inventaire different'
   rows=[]; data[name]={}
   for info in z.infolist():
    crc=f'{info.CRC:08x}'; assert crc==expected[info.filename],info.filename+' CRC inattendu'
    b=z.read(info); data[name][info.filename]=b
    rows.append(dict(name=info.filename,bytes=len(b),crc32=crc,sha1=hashlib.sha1(b).hexdigest()))
   report[name]=dict(sha256=sha(p.read_bytes()),files=rows)
 return report,data

def main_image(r):
 out=bytearray(0x300000)
 for lane,n in enumerate(('247eaa03.bin','247eaa04.bin')): out[lane:0x100000:2]=r[n]
 for lane,n in enumerate(('247b01.23n','247b02.21n')):
  out[0x200000+lane:0x300000:2]=r[n][:0x80000]
  out[0x100000+lane:0x200000:2]=r[n][0x80000:]
 return out

def translate(r,start):
 # Limited, deliberately fail-closed translator for the initial straight-line block and DBRA loop.
 # No dynamic opcode dispatch in generated C; MMIO is a trace only, no hardware simulation.
 w=lambda a:struct.unpack_from('>H',r,a)[0]
 l=lambda a:struct.unpack_from('>I',r,a)[0]
 pc=start; instructions=[]
 for _ in range(24):
  op=w(pc); size=2
  if op==0x13fc: size=8; val=w(pc+2)&255; addr=l(pc+4); code=f'write_mmio(0x{addr:08x}u, 0x{val:02x}u, 1);'
  elif op==0x46fc: size=4; code=f'sr=0x{w(pc+2):04x}u;'
  elif op&0xf100==0x7000:
   n=(op>>9)&7; v=op&255; v=v if v<128 else v-256; code=f'd[{n}]=(uint32_t)(int32_t)({v}); set_nz(d[{n}],32);'
  elif op&0xf1ff==0x303c: size=4; n=(op>>9)&7; code=f'd[{n}]=(d[{n}]&0xffff0000u)|0x{w(pc+2):04x}u; set_nz(d[{n}],16);'
  elif op==0x4e71: code='(void)0;'
  elif op&0xfff8==0x51c8:
   size=4; n=op&7; dest=pc+2+struct.unpack_from('>h',r,pc+2)[0]; assert dest in [x[0] for x in instructions]; code=f'd[{n}]=(d[{n}]&0xffff0000u)|((d[{n}]-1u)&0xffffu); if((d[{n}]&0xffffu)!=0xffffu) goto L{dest:06x};'
  elif op&0xf1f8==0x2040: n=(op>>9)&7; src=op&7; code=f'a[{n}]=d[{src}];'
  else: break
  if op==0x13fc: code+=f' set_nz(0x{val:02x}u,8);'
  instructions.append((pc,code)); pc+=size
 targets={pc+2+struct.unpack_from('>h',r,pc+2)[0] for pc,_ in instructions if w(pc)&0xfff8==0x51c8}
 body='\n'.join((f'L{addr:06x}: ' if addr in targets else '')+'steps++; '+code for addr,code in instructions)
 source='''#include <stdint.h>
#include <stdio.h>
static uint32_t d[8], a[8], sr=0x2700, steps, writes;
static void set_nz(uint32_t v,unsigned bits) { uint32_t mask=bits==32?UINT32_MAX:((1u<<bits)-1u); v&=mask; sr=(sr&~15u)|(v==0?4u:0u)|(v&(1u<<(bits-1))?8u:0u); }
static void write_mmio(uint32_t addr,uint32_t value,unsigned width) { writes++; printf("MMIO %08x %u %08x\\n",addr,width,value); }
int main(void) {
'''+f'a[7]=0x{l(0):08x}u;\n'+body+f'\nprintf("STOP PC={pc:06x} STEPS=%u WRITES=%u D0=%08x SR=%04x A0=%08x SP=%08x\\n",steps,writes,d[0],sr,a[0],a[7]);\nreturn 0;\n}}\n'
 return source,pc,len(instructions)
def run():
 ap=argparse.ArgumentParser(); ap.add_argument('--roms',type=P,default=P(__file__).parent/'roms'); ap.add_argument('--out',type=P,default=P(__file__).parent/'resultats'); ap.add_argument('--native',action='store_true'); args=ap.parse_args(); args.out.mkdir(parents=True,exist_ok=True)
 report,data=read_archives(args.roms,EXPECTED); r=main_image(data['rungun.zip']); sp,pc=struct.unpack_from('>II',r); bios=data['konamigx.zip']['300a01.34k']; bsp,bpc=struct.unpack_from('>II',bios)
 assert (sp,pc)==(0x3a0000,0x72c); assert (bsp,bpc)==(0xc20000,0x100)
 source,stop,n=translate(r,pc); (args.out/'bootstrap_generated.c').write_text(source)
 result=dict(version='0.0.1',archives=report,run_and_gun=dict(main_image_bytes=len(r),main_image_sha256=sha(r),initial_sp=hex(sp),reset_pc=hex(pc),translated_instructions=n,stop_pc=hex(stop)),konami_gx_bios=dict(initial_sp=hex(bsp),reset_pc=hex(bpc)),native_test='not requested')
 if args.native:
  cc=shutil.which('gcc') or shutil.which('clang'); assert cc,'Compilateur C indisponible'
  exe=args.out.resolve()/('bootstrap.exe' if __import__('os').name=='nt' else 'bootstrap'); subprocess.run([cc,'-std=c11','-Wall','-Wextra','-Werror','-O2',str(args.out/'bootstrap_generated.c'),'-o',str(exe)],check=True)
  text=subprocess.check_output([str(exe)],text=True,timeout=10); (args.out/'native_trace.txt').write_text(text); result['native_test']=text.strip()
 (args.out/'audit.json').write_text(json.dumps(result,indent=2)); print(json.dumps({k:v for k,v in result.items() if k!='archives'},indent=2))
if __name__=='__main__': run()
