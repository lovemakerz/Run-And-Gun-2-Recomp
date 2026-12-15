"""Portable language preference; automatic is resolved by the Win32 host."""
import json, re
from portable_v078 import atomic_bytes

def read_language(path):
    try:
        value=json.loads(path.read_text(encoding='utf-8')).get('language')
        return value if type(value) is int and value in (0,1,2) else 0
    except (OSError,ValueError,TypeError,AttributeError):return 0

def remember_language(path,host_log):
    try:
        matches=re.findall(r'^LIVE_LANGUAGE preference=([012])\s*$',host_log.read_text(encoding='utf-8',errors='replace'),re.M)
        if matches:atomic_bytes(path,json.dumps({'language':int(matches[-1])}).encode('utf-8'))
    except OSError as e:print('Language preference not saved: '+str(e),flush=True)
