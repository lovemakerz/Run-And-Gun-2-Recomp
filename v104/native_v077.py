#!/usr/bin/env python3
"""Preserve V073 CPU translation and runtime; mark the V077 graphics host."""
import argparse,json,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parent
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--roms',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args();out=a.out.resolve()
 subprocess.run([sys.executable,str(ROOT/'native_v073.py'),'--roms',str(a.roms.resolve()),'--out',str(out)],check=True)
 audit=out/'audit.json';report=json.loads(audit.read_text());report.update(version='0.0.77',host_menu=True);audit.write_text(json.dumps(report,indent=2)+'\n')
