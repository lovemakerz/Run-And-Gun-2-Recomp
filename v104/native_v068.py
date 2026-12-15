#!/usr/bin/env python3
"""V061 translations with opt-in wide projection bounds at verified ROM instructions."""
import argparse,json,re,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parent
SITES={**{x:('0xff41u','tmp','0c46ff41') for x in (0xd61e,0xd772,0xd906,0xda44)},**{x:('0xbfu','tmp','0c4600bf') for x in (0xd62e,0xd782,0xd916,0xda54)},0x2b074:('tmp','d[6]','bc720000'),0x2b09a:('tmp','d[6]','bc720000')}
def patch_source(data,rom):
 marker='#include "runtime_v061.h"'
 if data.count(marker)!=1:raise RuntimeError('Unexpected runtime header')
 data=data.replace(marker,marker+'\n#include "sprite_visibility_v063.h"',1)
 for pc,(old,value,opcode) in SITES.items():
  if rom[pc:pc+4]!=bytes.fromhex(opcode):raise RuntimeError(f'ROM mismatch {pc:06x}')
  lines=re.findall(rf'^L{pc:06x}:.*$',data,re.M)
  if len(lines)!=1:raise RuntimeError(f'Label mismatch {pc:06x}')
  original=f'alu_sub({value},{old},2,0)'
  if lines[0].count(original)!=1:raise RuntimeError(f'Comparison mismatch {pc:06x}')
  data=data.replace(lines[0],lines[0].replace(original,f'alu_sub({value},rg_live_sprite_limit(0x{pc:x}u,{old},{value}),2,0)'),1)
 data=data.replace('rg_live_sprite_limit(', 'rg_trace_compare(')
 for pc in (0xd5ac,0xd704,0xd9d6):
  if rom[pc:pc+4]!=bytes.fromhex('0c430117'):raise RuntimeError(f'ROM angle guard mismatch {pc:06x}')
  lines=re.findall(rf'^L{pc:06x}:.*$',data,re.M)
  if len(lines)!=1 or lines[0].count('alu_sub(tmp,0x117u,2,0)')!=1:raise RuntimeError(f'Angle guard mismatch {pc:06x}')
  data=data.replace(lines[0],lines[0].replace('alu_sub(tmp,0x117u,2,0)',f'alu_sub(tmp,rg_trace_angle(0x{pc:x}u,0x117u,tmp),2,0)'),1)
 return data

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--roms',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args();out=a.out.resolve()
 subprocess.run([sys.executable,str(ROOT/'native_v061.py'),'--roms',str(a.roms.resolve()),'--out',str(out)],check=True)
 src=out/'combined_generated.c';src.write_text(patch_source(src.read_text(),(out/'main_image.bin').read_bytes()).replace('\"runtime_v061.h\"','\"runtime_v068.h\"',1),encoding='utf-8',newline='\n')
 audit=out/'audit.json';report=json.loads(audit.read_text());report.update(version='0.0.68',wide_sprite_sites=[f'{pc:06x}' for pc in SITES]);audit.write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
