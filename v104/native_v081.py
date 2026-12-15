#!/usr/bin/env python3
"""Preserve V080 translation and enable real graphics ROM readback."""
import argparse,json,subprocess,sys,re
from native_core_v057 import Z80
from pathlib import Path
ROOT=Path(__file__).resolve().parent
def sound_extension(rom):
 z=Z80(rom);z.build();old=dict(z.blocks);assert len(old)==5877
 # The dispatch at 4ABF jumps to code for command 0 and EE..FF only.
 # Other entries point to sound data and must NOT be translated as code.
 assert rom[0x4abf]==0xe9
 targets=[int.from_bytes(rom[0x4552+2*i:0x4554+2*i],'little') for i in (0,*range(0xee,0x100))]
 for p in targets:z.target(p)
 z.build();assert not z.unsupported and all(z.blocks.get(p)==v for p,v in old.items())
 return z,targets

def patch_sound(source,z):
 begin=source.index('static void zstep(void){switch(zpc){')
 end=source.index('default:zstop("untranslated target");}}',begin)+len('default:zstop("untranslated target");}}')
 original=source[begin:end]
 cases=dict(re.findall(r'^case (0x[0-9a-f]+): (.*)$',original,re.M))
 extended=dict(re.findall(r'^case (0x[0-9a-f]+): (.*)$',z.step_source(),re.M))
 assert len(cases)==5877 and len(extended)==6011 and all(extended.get(k)==v for k,v in cases.items()), "Z80 baseline changed"
 added=''.join(f'case {k}: {v}\n' for k,v in extended.items() if k not in cases)
 return source[:begin]+original.replace('default:zstop("untranslated target");}}',added+'default:zstop("untranslated target");}}')+source[end:]

if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--roms',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args();out=a.out.resolve()
 subprocess.run([sys.executable,str(ROOT/'native_v080.py'),'--roms',str(a.roms.resolve()),'--out',str(out)],check=True)
 src=out/'combined_generated.c';s=src.read_text();assert s.count('#include "runtime_v080.h"')==1;z,targets=sound_extension((out/'z80_rom.bin').read_bytes());s=patch_sound(s,z);src.write_text(s.replace('#include "runtime_v080.h"','#include "runtime_v081.h"'),encoding='utf-8',newline='\n')
 audit=out/'audit.json';report=json.loads(audit.read_text());report.update(version='0.0.81',bios_graphics_readback=True,z80_translated=len(z.blocks),bios_sound_targets=[hex(p) for p in targets]);audit.write_text(json.dumps(report,indent=2)+'\n')
