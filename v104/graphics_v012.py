"""Experimental snapshot compositor. No real-time rendering or widescreen.
Hardware register interpretation informed by MAME's K053936 and K055673 models.
See SOURCES_GRAPHIQUES.txt and LICENSE_REFERENCE.txt.
"""
import struct
from pathlib import Path
from graphics_v011 import parse, png, terrain_entry, terrain_pixel, sprite_rom, sprite_pixel, active_objects
from video_preview import pixel, rgb
W,H=416,224
X0,Y0=88,24

def signed16(v):
    v &= 65535
    return v-65536 if v>=32768 else v

def project_row(ctrl,lines,y,x=X0):
    # Coordinates are in units of 1/2048 source pixels.
    x-=34; y-=9
    if ctrl[7]&64:
        a,b,dx,dy=lines[(y&511)*4:(y&511)*4+4]
        sx=256*signed16(a+ctrl[0]); sy=256*signed16(b+ctrl[1])
        dx=signed16(dx)*(256 if ctrl[6]&0x8000 else 1)
        dy=signed16(dy)*(256 if ctrl[6]&0x80 else 1)
    else:
        ly,lz,dx,dy=map(signed16,ctrl[2:6]); ls=256 if ctrl[6]&0x4000 else 1; hs=256 if ctrl[6]&64 else 1
        sx=256*signed16(ctrl[0])+y*ly*ls; sy=256*signed16(ctrl[1])+y*lz*ls
        dx*=hs;dy*=hs
    return sx+x*dx,sy+x*dy,dx,dy

def terrain_layer(vram,rom,ctrl,lines):
    layer=[None]*(W*H);entries=[terrain_entry(vram,i) for i in range(16384)]
    # Window/clipping flags not fully implemented: use only visible raster and bounds.
    for y in range(H):
        sx,sy,dx,dy=project_row(ctrl,lines,y+Y0)
        for x in range(W):
            u,v=sx//2048,sy//2048;sx+=dx;sy+=dy
            if not (0<=u<2048 and 0<=v<2048):continue
            code,col,fx,fy=entries[v//16*128+u//16];tx,ty=u%16,v%16
            pen=terrain_pixel(rom,code,15-tx if fx else tx,15-ty if fy else ty)
            if pen:layer[y*W+x]=16*col+pen
    return layer

def text_layer(vram,rom):
    layer=[None]*(W*H)
    for y in range(H):
        sy=y+Y0
        for x in range(W):
            sx=x+X0;i=(sy//8*64+sx//8)*4;attr=vram[i+1];code=((attr&15)<<8)|vram[i+3]
            pen=pixel(rom,code,sx%8,sy%8)
            if pen:layer[y*W+x]=(attr>>4)*16+pen
    return layer

def scale(v):
    v &=1023
    return (0x400000+v//2)//v if v else 0x800000

def tile_offset(x,y):
    return sum(((x>>i)&1)<<(2*i) | ((y>>i)&1)<<(2*i+1) for i in range(3))

def object_geometry(words,reg,opset):
    flags,code,y,x,zy,zx,attr,_=words
    nx=1<<((flags>>8)&3);ny=1<<((flags>>10)&3)
    dx=scale(zy if flags&0x4000 else zx);dy=scale(zy)
    fx=bool(flags&0x1000);fy=bool(flags&0x2000)
    x &=1023;y &=1023
    mx=bool(attr&0x4000);my=bool(attr&0x8000)
    if mx:fx=False
    if reg[5]&8:dx//=2;x=x//2+1
    if reg[5]&1:x=-x;fx=fx if mx else not fx
    if reg[5]&2:y=-y;fy=fy if my else not fy
    wrap=512 if opset&0x40 else 1024
    x=(x-signed16(int.from_bytes(reg[:2],'big')))%wrap
    y=(-y-signed16(int.from_bytes(reg[2:4],'big')))%wrap
    if x>=wrap-(64 if wrap==512 else 384):x-=wrap
    if y>=wrap-(128 if wrap==512 else 512):y-=wrap
    x-=8+(dx*nx//8192)+X0;y-=15+(dy*ny//8192)+Y0
    return x,y,nx,ny,dx,dy,fx,fy,mx,my

def sprite_layer(dma,rom,reg,objset):
    layer=[None]*(W*H);drawn=0;skipped=0;opset=int.from_bytes(objset[12:14],'big')
    objs=active_objects(dma)
    # Back-to-front approximation; ties resolved by slot. Shadows are not rendered.
    objs.sort(key=lambda item:(item[1][0]&255,item[0]),reverse=not bool(opset&16))
    for _,words in objs:
        flags,code,_,_,_,_,attr,_=words
        if attr&0x3000:skipped+=1;continue
        ox,oy,nx,ny,dx,dy,fx,fy,mx,my=object_geometry(words,reg,opset)
        bx=sum(((code>>(2*i))&1)<<i for i in range(3));by=sum(((code>>(2*i+1))&1)<<i for i in range(3));base=code&~63
        visible=False
        for ty in range(ny):
            y0=oy+(dy*ty+2048)//4096;y1=oy+(dy*(ty+1)+2048)//4096
            if y1<=0 or y0>=H or y1<=y0:continue
            flipy=(not fy)^ (2*ty>=ny) if my else fy
            sy=ny-1-ty if flipy else ty
            for tx in range(nx):
                x0=ox+(dx*tx+2048)//4096;x1=ox+(dx*(tx+1)+2048)//4096
                if x1<=0 or x0>=W or x1<=x0:continue
                flipx=(not fx)^(2*tx<nx) if mx else fx
                sx=nx-1-tx if flipx else tx
                tile=base+tile_offset((bx+sx)&7,(by+sy)&7)
                for y in range(max(y0,0),min(y1,H)):
                    py=(y-y0)*16//(y1-y0);py=15-py if flipy else py
                    for x in range(max(x0,0),min(x1,W)):
                        px=(x-x0)*16//(x1-x0);px=15-px if flipx else px
                        pen=sprite_pixel(rom,tile,px,py)
                        if not pen or (pen==15 and attr&0xc00):continue
                        layer[y*W+x]=(0x20|(attr&31))*16+pen;visible=True
        drawn+=visible
    return layer,dict(active=len(objs),visible=drawn,skipped_reserved=skipped)

def compose(path,roms,out):
    base,roz,line,ctrl,sys,objreg,objctrl=parse(path);out=Path(out)
    ctrl=struct.unpack('>16H',ctrl);lines=struct.unpack('>1024H',line)
    # Snapshot retains only one DMA latch. In single-screen mode bank 0 is displayed.
    # For dual-screen snapshots produce bank 0 as a diagnostic, not a synchronized frame.
    pal=base[5:5+0x800];t=terrain_layer(roz[:0x10000],roms['247a13'],ctrl,lines)
    s,stats=sprite_layer(base[-0x1000:],sprite_rom(roms),objctrl,objreg)
    text=text_layer(base[5+0x1000:5+0x3000],roms['247-a12'])
    layers=[s,t,text] if sys[8]&0x40 else [t,s,text]
    result=bytearray(W*H*3)
    for i in range(W*H):
        idx=next((l[i] for l in reversed(layers) if l[i] is not None),0)
        result[i*3:i*3+3]=rgb(pal,idx)
    png(out/'composite.png',W,H,result)
    for name,l in [('projected_terrain',t),('projected_sprites',s),('projected_text',text)]:
        png(out/(name+'.png'),W,H,b''.join(rgb(pal,i) if i is not None else bytes(3) for i in l))
    return dict(width=W,height=H,display_bank=0,single_screen=bool(sys[8]&16),terrain_pixels=sum(i is not None for i in t),sprite_pixels=sum(i is not None for i in s),text_pixels=sum(i is not None for i in text),**stats,limitations='snapshot only; shadow/window/priority and DMA timing approximate; no MAME frame comparison')
