/* GX high-resolution raster adapter: V104 fractional PSAC lines and scaled
   sprite geometry; native HUD pixels replicated after V031 edge anchoring.
   No resize of the completed native frame is used for terrain/sprites. */
#ifndef GX_HD_H
#define GX_HD_H
#include "gx_renderer.h"
#define GX_HD_MAX_PIXELS (512u*224u*9u)
typedef struct {GXRenderer overlay;uint32_t image[GX_HD_MAX_PIXELS];uint8_t sprite_depth[GX_HD_MAX_PIXELS];uint64_t frames,terrain_pixels,sprite_pixels;} GXHDRenderer;
typedef struct {int64_t sx,sy,dx,dy;} GXHDLine;
static inline unsigned gx_hd_scale(unsigned n){return n>=1&&n<=3?n:1;}
static inline int64_t gx_hd_abs(int64_t x){return x<0?-x:x;}
static inline GXHDLine gx_hd_line(const uint8_t *m,unsigned width,int row){
 const uint8_t *ctrl=m+0xe00000,*lines=m+0xe60000;unsigned c[16];for(unsigned i=0;i<16;i++)c[i]=(uint16_t)gx_sreg(ctrl,i);
 GXHDLine t;int yy=row+15,pad=((int)width-384)/2;
 if(c[7]&0x40){const uint8_t *l=lines+((yy+1)&511)*8;t.sx=256*(int64_t)(int16_t)(gx_sreg(l,0)+c[0]);t.sy=256*(int64_t)(int16_t)(gx_sreg(l,1)+c[1]);t.dx=gx_sreg(l,2);t.dy=gx_sreg(l,3);if(c[6]&0x8000)t.dx*=256;if(c[6]&0x80)t.dy*=256;}
 else{int64_t ix=(int16_t)c[2],iy=(int16_t)c[3];t.dx=(int16_t)c[4];t.dy=(int16_t)c[5];if(c[6]&0x4000){ix*=256;iy*=256;}if(c[6]&0x40){t.dx*=256;t.dy*=256;}t.sx=256*(int64_t)(int16_t)c[0]+(yy+1)*ix;t.sy=256*(int64_t)(int16_t)c[1]+(yy+1)*iy;}
 t.sx+=(36-pad)*t.dx;t.sy+=(36-pad)*t.dy;return t;
}
static inline void gx_hd_terrain(GXHDRenderer *h,const GXRenderer *r,const uint8_t *m,const uint8_t *pal,unsigned width,unsigned n){
 const uint8_t *map=m+0xf00000;unsigned w=width*n;int64_t den=2048*(int64_t)n*n;
 for(unsigned y=0;y<224*n;y++){unsigned row=y/n,fy=y%n;GXHDLine a=gx_hd_line(m,width,(int)row),b=gx_hd_line(m,width,row<223?(int)row+1:(int)row);
  if(gx_hd_abs(b.sx-a.sx)>=2048*64||gx_hd_abs(b.sy-a.sy)>=2048*64||gx_hd_abs(b.dx-a.dx)>=2048||gx_hd_abs(b.dy-a.dy)>=2048)fy=0;
  int64_t sx=(a.sx*n+(b.sx-a.sx)*fy)*n,sy=(a.sy*n+(b.sy-a.sy)*fy)*n,dx=a.dx*n+(b.dx-a.dx)*fy,dy=a.dy*n+(b.dy-a.dy)*fy;
  for(unsigned x=0;x<w;x++,sx+=dx,sy+=dy){uint64_t address=((uint64_t)gx_floor(sy,den)&8191)*2048+((uint64_t)gx_floor(sx,den)&8191);if(address>=2048u*2048u)continue;
   unsigned u=(unsigned)(address%2048),v=(unsigned)(address/2048),entry=gx_be16(map+2*((u/16)*128+v/16)),px=u&15,py=v&15;if(entry&0x4000)px=15-px;if(entry&0x8000)py=15-py;
   unsigned pen=r->terrain[(entry&8191)*256+px*16+py];if(pen){h->image[y*w+x]=gx_color(pal,0x1800+((entry>>13)&1)*256+pen);h->terrain_pixels++;}
  }
 }
}
static inline void gx_hd_sprite(GXHDRenderer *hd,GXRenderer *r,const uint8_t *m,const uint8_t *ram,const uint8_t *pal,unsigned width,unsigned offset,unsigned n){
 static const unsigned xo[8]={0,1,4,5,16,17,20,21},yo[8]={0,2,8,10,32,34,40,42};const uint8_t *p=ram+offset;
 unsigned flags=gx_be16(p),code=gx_be16(p+2),attr=gx_be16(p+12),size=(flags>>8)&15,w=1u<<(size&3),h=1u<<(size>>2);
 unsigned banks=gx_be16(m+0xd4a018+(code>>15)*2),bank=(code&0x4000)?(banks>>8)&15:banks&15;code=(bank<<14)|(code&16383);
 unsigned xa=(code&1)|((code>>1)&2)|((code>>2)&4),ya=((code>>1)&1)|((code>>2)&2)|((code>>3)&4);code&=~63u;
 int fx=!!(flags&0x1000),fy=!!(flags&0x2000),mx=!!(attr&0x4000),my=!!(attr&0x8000);if(mx)fx=0;
 unsigned zy=gx_be16(p+8)&1023,zx=(flags&0x4000)?zy:gx_be16(p+10)&1023;zy=zy?(0x400000+(zy>>1))/zy:0x800000;zx=zx?(0x400000+(zx>>1))/zx:0x800000;
 int ox=gx_be16(p+6)&1023,oy=gx_be16(p+4)&1023;unsigned obj1=m[0xd48005],op=gx_be16(m+0xd4a01c);if(obj1&1){ox=-ox;if(!mx)fx=!fx;}if(obj1&2){oy=-oy;if(!my)fy=!fy;}
 int wrap=(op&0x40)?512:1024;ox=((ox-81)-(int16_t)gx_be16(m+0xd48000))&(wrap-1);oy=(-(oy+23)-(int16_t)gx_be16(m+0xd48002))&(wrap-1);if(ox>=wrap-(wrap==512?64:384))ox-=wrap;if(oy>=wrap-(wrap==512?128:512))oy-=wrap;
 ox-=(int)(zx*w)>>13;oy-=(int)(zy*h)>>13;ox+=((int)width-384)/2;oy-=16;ox*=(int)n;oy*=(int)n;
 unsigned cmode=op&7;if(cmode>4)cmode=4;static const unsigned coremask[5]={15,14,12,8,0},coreshift[5]={4,5,6,7,8};unsigned shift=coreshift[cmode],c18=((attr&255)<<shift)|(((op>>8)&coremask[cmode])<<12),wrport2=m[0xd58001];if(wrport2&4)c18&=0x3fff;else if(!(wrport2&8))c18=(c18&0x3fff)|((attr<<6)&0xc000);
 unsigned z=gx_sprite_depth(m,flags);
 unsigned on=(gx_mixreg(m,19)<<8)|255,color=((((gx_mixreg(m,27)&7)<<10)&~on)|(c18&on))>>shift;
 for(unsigned ty=0;ty<h;ty++)for(unsigned tx=0;tx<w;tx++){
  int sx=ox+(int)((zx*tx*n+2048)>>12),sy=oy+(int)((zy*ty*n+2048)>>12);int dw=ox+(int)((zx*(tx+1)*n+2048)>>12)-sx,dh=oy+(int)((zy*(ty+1)*n+2048)>>12)-sy;if(dw<=0||dh<=0||sx>=(int)(width*n)||sy>=(int)(224*n)||sx+dw<=0||sy+dh<=0)continue;
  unsigned cx=fx?w-1-tx:tx,cy=fy?h-1-ty:ty;int fpx=fx,fpy=fy;if(mx){fpx=(!fx)^((tx*2)<w);cx=fpx?w-1-tx:tx;}if(my){fpy=(!fy)^((ty*2)>=h);cy=fpy?h-1-ty:ty;}unsigned tile=code+xo[(cx+xa)&7]+yo[(cy+ya)&7];
  int y0=sy<0?0:sy,y1=sy+dh>(int)(224*n)?(int)(224*n):sy+dh,x0=sx<0?0:sx,x1=sx+dw>(int)(width*n)?(int)(width*n):sx+dw;
  for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){unsigned px=(unsigned)(x-sx)*16/(unsigned)dw,py=(unsigned)(y-sy)*16/(unsigned)dh;if(fpx)px=15-px;if(fpy)py=15-py;unsigned pen=gx_sprite_pen(r->sprites,tile,px,py);if(pen){if(((attr&0xc00)==0x400&&!(m[0xd48005]&0x20))||(pen==63&&(attr&0xc00))){uint32_t old=hd->image[y*width*n+(unsigned)x];hd->image[y*width*n+(unsigned)x]=((old&0xfefefe)>>1);}else if(gx_sprite_depth_write(&hd->sprite_depth[y*width*n+(unsigned)x],z)){hd->image[y*width*n+(unsigned)x]=gx_color(pal,color*64+pen);}hd->sprite_pixels++;}}
 }
}
static inline void gx_hd_frame(GXHDRenderer *h,GXRenderer *r,const GXBoard *b,const uint8_t *m,unsigned width,unsigned n){
 n=gx_hd_scale(n);if(n==1){memcpy(h->image,r->image,width*224*4);h->frames++;return;}
 unsigned bank=m[0xe40000]&1,disp=gx_mixreg(m,45),w=width*n;const uint8_t *pal=m+(bank?0xea0000:0xe80000);uint32_t bg=((gx_be16(m+0xd80000)&255)<<16)|gx_be16(m+0xd80002);
 for(unsigned i=0;i<w*224*n;i++)h->image[i]=bg;
 memset(h->sprite_depth,255,w*224*n);
 GXDraw list[261];unsigned count=0;static const unsigned layer_reg[5]={7,10,13,14,16};
 for(unsigned layer=0;layer<5;layer++)if(layer==4?disp!=0:(disp&(1u<<layer))){GXDraw d={gx_mixreg(m,layer_reg[layer])<<24,layer,0};list[count++]=d;}
 if(disp&16)for(unsigned i=0;i<256;i++){const uint8_t *s=m+0xd20000+(bank?0x1000:0)+i*16;unsigned flags=gx_be16(s),attr=gx_be16(s+12);if(!(flags&0x8000)||gx_stats_veil(m,s))continue;unsigned z=gx_sprite_depth(m,flags);GXDraw d={(gx_sprite_draw_priority(m,attr)<<24)|(z<<16)|i,5,(bank?0x1000:0)+i*16};list[count++]=d;}
 qsort(list,count,sizeof list[0],gx_draw_compare);h->overlay.ttl=r->ttl;h->overlay.sprites=r->sprites;h->overlay.terrain=r->terrain;
 for(unsigned j=0;j<count;j++){GXDraw *d=&list[j];if(d->kind==5)gx_hd_sprite(h,r,m,m+0xd20000,pal,width,d->index,n);else if(d->kind==4)gx_hd_terrain(h,r,m,pal,width,n);else{
  for(unsigned i=0;i<width*224;i++)h->overlay.image[i]=UINT32_MAX;
  gx_render_tile_layer(&h->overlay,b,m,pal,width,d->kind);
  for(unsigned y=0;y<224;y++)for(unsigned x=0;x<width;x++){uint32_t c=h->overlay.image[y*width+x];if(c==UINT32_MAX)continue;for(unsigned yy=0;yy<n;yy++)for(unsigned xx=0;xx<n;xx++)h->image[(y*n+yy)*w+x*n+xx]=c;}
 }}
 h->frames++;
}
#endif
