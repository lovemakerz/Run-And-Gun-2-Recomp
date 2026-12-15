"""Diagnostic TTL renderer. No terrain, sprites, crop or display timing. Stdlib only."""
import struct,zlib
from pathlib import Path

def pixel(rom,code,x,y):
    value=rom[code*32+y*4+x//2]
    return (value>>4) if x%2==0 else value&15

def rgb(pal,index):
    value=int.from_bytes(pal[2*index:2*index+2],'big')
    return bytes((v<<3)|(v>>2) for v in (value&31,(value>>5)&31,(value>>10)&31))

def render(state,rom,dst):
    state=Path(state).read_bytes()
    if len(rom)!=0x20000 or len(state)!=5+0x1000+0x4000+0x1000 or state[:5]!=b'RGV10':raise ValueError('Invalid video snapshot')
    w,h=1024,256;image=bytearray(w*h*3);counts=[]
    for bank in range(2):
        pal=state[5+bank*0x800:5+(bank+1)*0x800];vram=state[5+0x1000+bank*0x2000:5+0x1000+(bank+1)*0x2000]
        visible=0;nonblack=0
        for i in range(2048):
            attr=vram[4*i+1];code=((attr&15)<<8)|vram[4*i+3];color=attr>>4
            for y in range(8):
                for x in range(8):
                    pen=pixel(rom,code,x,y)
                    if not pen:continue
                    c=rgb(pal,color*16+pen);visible+=1;nonblack+=any(c)
                    off=3*((i//64*8+y)*w+bank*512+i%64*8+x);image[off:off+3]=c
        counts.append({'nontransparent':visible,'nonblack':nonblack})
    def chunk(t,v):return struct.pack('>I',len(v))+t+v+struct.pack('>I',zlib.crc32(t+v)&0xffffffff)
    rows=b''.join(b'\0'+image[y*w*3:(y+1)*w*3] for y in range(h))
    Path(dst).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(rows,9))+chunk(b'IEND',b''))
    return counts
