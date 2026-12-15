"""Compile-time base timing table only. MAME/Musashi, Karl Stenerud, BSD-3-Clause.
No instruction execution; generated native code receives a constant per PC.
Dynamic branch, MOVEM, multiplication and exception penalties are not modelled.
"""
import json
from pathlib import Path

def load_68000_cycles():
    result=[0]*65536
    entries=json.loads(Path(__file__).with_name('m68000_base_cycles.json').read_text())['entries']
    for pattern,mask,cycles in entries:
        extra=0
        while True:
            result[pattern|extra]=cycles
            extra=((extra|mask)+1)&(~mask&65535)
            if not extra:break
    return result

BASE_68000_CYCLES=load_68000_cycles()
