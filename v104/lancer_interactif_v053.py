#!/usr/bin/env python3
"""Build local ROM-derived native experimental player; never modify original ROM ZIPs."""
import argparse, hashlib, json, os, shutil, subprocess, sys, traceback
from pathlib import Path
from audit import read_archives
ROOT=Path(__file__).resolve().parent

def digest(path):
 h=hashlib.sha256()
 with path.open('rb') as f:
  for chunk in iter(lambda:f.read(1024*1024),b''):h.update(chunk)
 return h.hexdigest()

def fingerprint(roms,cc):
 # Conservatively include all local source dependencies, including imported older translators.
 files={p.name:digest(p) for p in sorted(ROOT.iterdir()) if p.is_file() and p.suffix in ('.py','.h','.c')}
 files.update({name:digest(roms/name) for name in ('rungun.zip',)})
 compiler=Path(shutil.which(cc) or cc).resolve()
 return {'schema':1,'sources_and_roms':files,'compiler':str(compiler),'compiler_sha256':digest(compiler),'platform':sys.platform,'python':sys.version,'flags':'-std=c11 -O0 -DRG_LIVE -Wall -Wextra -Werror -lm'}

def cache_valid(manifest,signature,out,names):
 try:
  data=json.loads(manifest.read_text(encoding='utf-8'))
  return data['signature']==signature and set(data['outputs'])==set(names) and all(digest(out/name)==data['outputs'][name] for name in names)
 except (OSError,ValueError,TypeError,KeyError):return False

