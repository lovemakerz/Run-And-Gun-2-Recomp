"""Portable control preferences. Log format is shared with the host's Win32 adapter."""
import json,re
from portable_v078 import atomic_bytes
DEFAULT=[0,1,37,39,38,40,90,88,67,13,53,13,14,11,12,0,1,2,6,4]
RESERVED={27,18,0x71,0x73,0x74,0x75,0xa4,0xa5}
def valid(values):
    return isinstance(values,list) and len(values)==20 and all(type(v) is int for v in values) and 0<=values[0]<=17 and 0<=values[1]<=2 and all(8<=v<=254 and v not in RESERVED for v in values[2:11]) and all(0<=v<15 for v in values[11:])
def read(path):
    try:
        obj=json.loads(path.read_text(encoding='utf-8'));v=obj['bindings']
        if valid(v):return v
    except (OSError,ValueError,TypeError,KeyError):pass
    return DEFAULT.copy()
def remember(path,log):
    try:text=log.read_text(encoding='utf-8',errors='replace')
    except OSError:return
    for line in reversed(text.splitlines()):
        if not re.fullmatch(r'LIVE_CONTROLS(?: [0-9]+){20}',line):continue
        values=list(map(int,line.split()[1:]))
        if valid(values):
            atomic_bytes(path,(json.dumps({'schema':1,'bindings':values},indent=2)+'\n').encode());return
