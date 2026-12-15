#!/usr/bin/env python3
"""Generate the V056 CPU translations with real-match callback with the V055 optimized runtime."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parent

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--roms', type=Path, default=ROOT/'roms')
    p.add_argument('--out', type=Path, required=True)
    args = p.parse_args()
    out = args.out.resolve()
    subprocess.run([sys.executable, str(ROOT/'native_core_v057.py'), '--roms', str(args.roms.resolve()), '--out', str(out)], check=True)
    src = out/'combined_generated.c'
    data = src.read_bytes()
    old = b'#include "runtime_v046.h"'
    if not data.startswith(old) or data.count(old) != 1:
        raise RuntimeError('Unexpected V049 generated source')
    data = data.replace(b'static void zstep(void){', b'#if defined(__GNUC__) && !defined(__clang__)\n#pragma GCC push_options\n#pragma GCC optimize ("O1", "no-inline")\n#endif\nstatic void zstep(void){', 1)
    marker = b'\nint main(int argc,char **argv){'
    if data.count(marker) != 1:
        raise RuntimeError('Unexpected main dispatch')
    data = data.replace(marker, b'\n#if defined(__GNUC__) && !defined(__clang__)\n#pragma GCC pop_options\n#endif\n'+marker, 1)
    src.write_bytes(data.replace(old, b'#if defined(__GNUC__) && !defined(__clang__)\n#pragma GCC push_options\n#pragma GCC optimize ("O2")\n#endif\n#include "runtime_v061.h"\n#if defined(__GNUC__) && !defined(__clang__)\n#pragma GCC pop_options\n#endif', 1))
    audit = out/'audit.json'
    report = json.loads(audit.read_text(encoding='utf-8'))
    report.update(version='0.0.61', cpu_base='0.0.57', interactive_runtime='runtime_v061.h')
    audit.write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')

if __name__ == '__main__':
    main()
