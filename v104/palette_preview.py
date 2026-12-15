"""Convert the fixed-size PPM palette diagnostic to PNG, using Python stdlib."""
import struct,zlib
from pathlib import Path

def convert(src,dst):
    w,h=512,256
    header=b'P6\n512 256\n255\n'
    data=Path(src).read_bytes()
    if not data.startswith(header) or len(data)!=len(header)+w*h*3:
        raise ValueError('Invalid palette diagnostic PPM')
    pixels=data[len(header):]
    def chunk(t,v):
        return struct.pack('>I',len(v))+t+v+struct.pack('>I',zlib.crc32(t+v)&0xffffffff)
    rows=b''.join(b'\x00'+pixels[y*w*3:(y+1)*w*3] for y in range(h))
    Path(dst).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(rows,9))+chunk(b'IEND',b''))
