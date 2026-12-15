#!/usr/bin/env python3
"""V069 translation unchanged; use macro-safe V070 runtime."""
import argparse,json,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parent
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--roms',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args();out=a.out.resolve()
 subprocess.run([sys.executable,str(ROOT/'native_v069.py'),'--roms',str(a.roms.resolve()),'--out',str(out)],check=True)
 src=out/'combined_generated.c';s=src.read_text();assert s.count('#include "runtime_v069.h"')==1;src.write_text(s.replace('#include "runtime_v069.h"','#include "runtime_v070.h"'),encoding='utf-8',newline='\n')
 audit=out/'audit.json';report=json.loads(audit.read_text());report.update(version='0.0.70',crowd_observer='00dac0');audit.write_text(json.dumps(report,indent=2)+'\n')
