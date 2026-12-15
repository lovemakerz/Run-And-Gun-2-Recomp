"""Offline graphics diagnostics, not a complete hardware renderer.
Hardware layouts referenced from MAME rungun.cpp and k053246_k053247_k055673.cpp.
No external dependencies. ROMs are read from user-supplied archives only.
"""
import struct,zlib,tempfile
from pathlib import Path
from video_preview import render as old_render,rgb
PREFIX=5+0x1000+0x4000+0x1000
EXT_SIZE=5+0x20000+0x800+32+32+16+8

def parse(path):
    s=Path(path).read_bytes()
    if len(s)!=PREFIX+EXT_SIZE or s[:5]!=b'RGV10' or s[PREFIX:PREFIX+5]!=b'EXT11':
        raise ValueError('Snapshot V011 invalide')
    e=s[PREFIX+5:]
    return s[:PREFIX],e[:0x20000],e[0x20000:0x20800],e[0x20800:0x20820],e[0x20820:0x20840],e[0x20840:0x20850],e[0x20850:]

def render_ttl(path,rom,dst):
    base,*_=parse(path)
    with tempfile.TemporaryDirectory() as d:
        f=Path(d)/'prefix.bin'; f.write_bytes(base)
        return old_render(f,rom,dst)

def png(path,w,h,pixels):
    if len(pixels)!=w*h*3:raise ValueError('Image size')
    def chunk(t,v):return struct.pack('>I',len(v))+t+v+struct.pack('>I',zlib.crc32(t+v)&0xffffffff)
    rows=b''.join(b'\0'+pixels[y*w*3:(y+1)*w*3] for y in range(h))
    Path(path).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(rows,9))+chunk(b'IEND',b''))

def terrain_pixel(rom,code,x,y):
    v=rom[(code&0x3fff)*128+y*8+x//2]
    return v&15 if x&1 else v>>4

def sprite_rom(roms):
    out=bytearray(0x800000)
    for i,name in enumerate(('247-a11','247-a08','247-a09','247-a10')):
        r=roms[name]
        if len(r)!=0x200000:raise ValueError('ROM sprite size')
        out[2*i::8]=r[::2];out[2*i+1::8]=r[1::2]
    return out

def sprite_pixel(rom,code,x,y):
    base=(code&0xffff)*128+y*8+(x//8)*4
    bit=7-x%8
    return sum(((rom[base+i]>>bit)&1)<<i for i in range(4))

def terrain_entry(vram,i):
    attr,code=struct.unpack_from('>HH',vram,i*4)
    return code&0x3fff,0x10+(attr&15),bool(code&0x4000),bool(code&0x8000)

def active_objects(dma):
    return [(i//16,struct.unpack_from('>8H',dma,i)) for i in range(0,len(dma),16) if dma[i]&128]

def atlas(path,rom,decode,count):
    # Diagnostic grayscale pen indices, not the game's palette or a screenshot.
    # Choose evenly distributed nonempty tiles without inventing their geometry.
    ids=[]
    for i in range(count):
        if any(rom[128*i:128*(i+1)]):ids.append(i)
    picked=ids[::max(1,(len(ids)+255)//256)][:256]
    w=h=256;im=bytearray(w*h*3)
    for k,code in enumerate(picked):
        for y in range(16):
            for x in range(16):
                pen=decode(rom,code,x,y)*17
                off=3*((k//16*16+y)*w+k%16*16+x);im[off:off+3]=bytes((pen,)*3)
    png(path,w,h,im)
    return dict(nonempty_rom_tiles=len(ids),sample_codes=picked)

def terrain_map(path,vram,pal,rom):
    # Raw tilemap, unprojected; no camera/line RAM or wrap behaviour inferred.
    w=h=2048;im=bytearray(w*h*3);active=0;pixels=0
    for i in range(16384):
        if not any(vram[i*4:i*4+4]):continue
        active+=1;code,color,fx,fy=terrain_entry(vram,i)
        for y in range(16):
            for x in range(16):
                pen=terrain_pixel(rom,code,15-x if fx else x,15-y if fy else y)
                if pen:
                    off=3*((i//128*16+y)*w+i%128*16+x);im[off:off+3]=rgb(pal,color*16+pen);pixels+=1
    png(path,w,h,im)
    return dict(nonzero_entries=active,nontransparent_pixels=pixels)

def render_extended(path,roms,out):
    base,roz,line,ctrl,sys,objreg,objctrl=parse(path)
    out=Path(out);sp=sprite_rom(roms);tr=roms['247a13']
    if len(tr)!=0x200000:raise ValueError('ROM terrain size')
    # Use DMA records only, do not claim inactive entries are rendered sprites.
    dma=base[-0x1000:];objects=active_objects(dma)
    result={'terrain_rom':atlas(out/'terrain_rom_atlas.png',tr,terrain_pixel,16384), 'sprite_rom':atlas(out/'sprite_rom_atlas.png',sp,sprite_pixel,65536), 'terrain_banks':[], 'active_sprite_records':len(objects),'sprite_codes':[o[1][1] for o in objects], 'line_nonzero_bytes':sum(bool(x) for x in line), 'roz_ctrl_words':list(struct.unpack('>16H',ctrl)), 'system_control':sys[8:10].hex(), 'sprite_registers':objreg.hex(), 'sprite_control':objctrl.hex()}
    for b in range(2):
        vram=roz[b*0x10000:(b+1)*0x10000];pal=base[5+b*0x800:5+(b+1)*0x800]
        result['terrain_banks'].append(terrain_map(out/f'terrain_bank{b}.png',vram,pal,tr))
    return result
