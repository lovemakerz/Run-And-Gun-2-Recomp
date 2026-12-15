/* CPU software GX renderer. Coordinates/bitplanes audited against the
   BSD-3-Clause MAME Konami devices; V104's source-coordinate widening policy.
   Alpha/shadow mixer effects remain provisional in this interactive beta. */
#ifndef GX_RENDERER_H
#define GX_RENDERER_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gx_board.h"
typedef struct {uint8_t *ttl,*sprites,*terrain;uint32_t image[512*224],hud_layer[384*224];uint8_t sprite_depth[512*224];uint64_t frames,sprite_pixels,tile_pixels,terrain_pixels,hud_moved_pixels,hud_layers_moved,hud_guard_rejects;} GXRenderer;
static inline unsigned gx_be16(const uint8_t *p){return ((unsigned)p[0]<<8)|p[1];}
static inline uint32_t gx_be32(const uint8_t *p){return (gx_be16(p)<<16)|gx_be16(p+2);}
static inline unsigned gx_mixreg(const uint8_t *m,unsigned i){return m[0xd50000+2*i];}
static inline unsigned gx_treg(const GXTileMem *t,unsigned i){return gx_be16(t->regs+2*i);}
static inline uint32_t gx_color(const uint8_t *pal,unsigned i){return gx_be32(pal+4*(i&8191))&0xffffff;}
static inline int gx_gfx_read(const char *folder,const char *name,uint8_t **out,size_t bytes){char path[4096];snprintf(path,sizeof path,"%s/%s",folder,name);FILE *f=fopen(path,"rb");if(!f)return 0;*out=malloc(bytes);if(!*out){fclose(f);return 0;}size_t got=fread(*out,1,bytes,f);int c=fgetc(f);fclose(f);return got==bytes&&c==EOF;}
static inline int gx_renderer_init(GXRenderer *r,const char *folder){memset(r,0,sizeof *r);return gx_gfx_read(folder,"ttl.bin",&r->ttl,0x200000)&&gx_gfx_read(folder,"sprites.bin",&r->sprites,0x1800000)&&gx_gfx_read(folder,"terrain.bin",&r->terrain,0x200000);}
static inline unsigned gx_ttl_pen(const uint8_t *rom,unsigned code,unsigned x,unsigned y){static const unsigned plane[8]={7,3,5,1,6,2,4,0};unsigned addr=(code&32767)*64+y*8,value=0;for(unsigned i=0;i<8;i++)value|=((rom[addr+plane[i]]>>(7-x))&1)<<(7-i);return value;}
static inline unsigned gx_sprite_pen(const uint8_t *rom,unsigned code,unsigned x,unsigned y){unsigned addr=(code&131071)*192+y*12+(x>=8?6:0),value=0;for(unsigned i=0;i<6;i++)value|=((rom[addr+i]>>(7-(x&7)))&1)<<i;return value;}
static inline int64_t gx_floor(int64_t v,int64_t d){return v/d-((v%d)<0);}
static inline int gx_sreg(const uint8_t *p,unsigned i){return (int16_t)gx_be16(p+2*(i^1));}
static inline void gx_render_terrain(GXRenderer *r,const uint8_t *m,const uint8_t *pal,unsigned width){
 const uint8_t *ctrl=m+0xe00000,*map=m+0xf00000,*lines=m+0xe60000;unsigned c[16];for(unsigned i=0;i<16;i++)c[i]=(uint16_t)gx_sreg(ctrl,i);int pad=((int)width-384)/2;
 for(int y=0;y<224;y++){int yy=y+15;int64_t sx,sy,dx,dy;
  if(c[7]&0x40){const uint8_t *l=lines+((yy+1)&511)*8;sx=256*(int64_t)(int16_t)(gx_sreg(l,0)+c[0]);sy=256*(int64_t)(int16_t)(gx_sreg(l,1)+c[1]);dx=gx_sreg(l,2);dy=gx_sreg(l,3);if(c[6]&0x8000)dx*=256;if(c[6]&0x80)dy*=256;}
  else{int64_t ix=(int16_t)c[2],iy=(int16_t)c[3];dx=(int16_t)c[4];dy=(int16_t)c[5];if(c[6]&0x4000){ix*=256;iy*=256;}if(c[6]&0x40){dx*=256;dy*=256;}sx=256*(int64_t)(int16_t)c[0]+(yy+1)*ix;sy=256*(int64_t)(int16_t)c[1]+(yy+1)*iy;}
  sx+=(36-pad)*dx;sy+=(36-pad)*dy;
  for(unsigned x=0;x<width;x++,sx+=dx,sy+=dy){uint64_t a=((uint64_t)gx_floor(sy,2048)&8191)*2048+((uint64_t)gx_floor(sx,2048)&8191);if(a>=2048u*2048u)continue;unsigned u=(unsigned)(a%2048),v=(unsigned)(a/2048);unsigned entry=gx_be16(map+2*((u/16)*128+v/16));unsigned px=u&15,py=v&15;if(entry&0x4000)px=15-px;if(entry&0x8000)py=15-py;unsigned pen=r->terrain[(entry&8191)*256+px*16+py];if(pen){r->image[y*width+x]=gx_color(pal,0x1800+((entry>>13)&1)*256+pen);r->terrain_pixels++;}}
 }
}
/* V104 policy: widen court scenes, preserve menus in their original format.
   A/B + OBJ stay enabled during court cut-ins and dunks, when C/D may be off.
   Selection lacks A/B. Hold six presented frames through temporary disables. */
static inline unsigned gx_render_width(const uint8_t *m,unsigned requested_wide){unsigned inputs=gx_mixreg(m,45);return requested_wide&&inputs!=0x1f&&inputs!=0x3f&&(inputs&19)==19?512:384;}
/* The captured court sequences update OBJ bank selector 1 one displayed
   frame after changing the associated sprite codes. Only the low nibble
   of this high register byte is used by selector 1. */
static inline unsigned gx_court_bank_delay(const uint8_t *m){
 unsigned layers=gx_mixreg(m,45);
 return layers==0x5f||layers==0x5d||layers==0x57||layers==0x53||
        layers==0xff||layers==0xf7||layers==0xf3;
}
static inline void gx_court_complete_bank(uint8_t *pending,const uint8_t *next){
 pending[0xd4a018]=(uint8_t)((pending[0xd4a018]&0xf0)|(next[0xd4a018]&0x0f));
}
typedef struct {unsigned width,menu_frames;} GXAspect;
static inline unsigned gx_present_width(GXAspect *s,const uint8_t *m,unsigned requested_wide){
 /* The quarter statistics enable SUB1 (0x20) instead of the court's SUB2 (0x40). */
 if(!requested_wide||gx_mixreg(m,45)==0x3f){s->width=384;s->menu_frames=0;}
 else if(gx_render_width(m,1)==512){s->width=512;s->menu_frames=0;}
 /* Match animation: the mixer drops layer B while A, OBJ and the
    remaining court layers stay active. Keep an established wide scene. */
 else if(s->width==512&&(gx_mixreg(m,45)==0x5d||gx_mixreg(m,45)==0x1f))s->menu_frames=0;
 else if(s->width!=512||++s->menu_frames>=6)s->width=384;
 return s->width;
}
/* V104 HUD policy adapted to GX's separate top/bottom TTL layers: relocate
   complete edge groups only when their separation lines are transparent.
   UINT32_MAX means transparent; opaque black is a real HUD pixel. */
static inline unsigned gx_hud_ink(const uint32_t *p,unsigned x0,unsigned x1,unsigned y0,unsigned y1){unsigned n=0;for(unsigned y=y0;y<y1;y++)for(unsigned x=x0;x<x1;x++)n+=p[y*384+x]!=UINT32_MAX;return n;}
static inline unsigned gx_hud_clear_vertical(const uint32_t *p,unsigned x,unsigned y0,unsigned y1){return gx_hud_ink(p,x-1,x+1,y0,y1)==0;}
static inline unsigned gx_hud_clear_horizontal(const uint32_t *p,unsigned y,unsigned x0,unsigned x1){return gx_hud_ink(p,x0,x1,y-1,y+1)==0;}
static inline void gx_hud_compose(GXRenderer *r,unsigned layer){
 const uint32_t *p=r->hud_layer;unsigned y0=layer==2?0:160,y1=layer==2?36:224,left=layer==2?128:168,right=layer==2?256:208;
 unsigned paired=gx_hud_ink(p,0,left,y0,y1)>=32&&gx_hud_ink(p,right,384,y0,y1)>=32;
 unsigned move_left=paired&&gx_hud_clear_vertical(p,left,y0,y1)&&gx_hud_clear_horizontal(p,layer==2?36:160,0,left);
 unsigned move_right=paired&&gx_hud_clear_vertical(p,right,y0,y1)&&gx_hud_clear_horizontal(p,layer==2?36:160,right,384);
 if(move_left||move_right)r->hud_layers_moved++;
 if(paired&&(!move_left||!move_right))r->hud_guard_rejects++;
 for(unsigned y=0;y<224;y++)for(unsigned x=0;x<384;x++){
  uint32_t color=p[y*384+x];if(color==UINT32_MAX)continue;
  unsigned dest=x+64;
  if(y>=y0&&y<y1){if(move_left&&x<left){dest=x;r->hud_moved_pixels++;}else if(move_right&&x>=right){dest=x+128;r->hud_moved_pixels++;}}
  r->image[y*512+dest]=color;
 }
}
static inline void gx_render_tile_layer(GXRenderer *r,const GXBoard *b,const uint8_t *m,const uint8_t *pal,unsigned width,unsigned layer){
 unsigned relocate=width==512&&(layer==2||layer==3);if(relocate)for(unsigned i=0;i<384*224;i++)r->hud_layer[i]=UINT32_MAX;
 const GXTileMem *t=&b->tiles;unsigned yr=gx_treg(t,8+layer),xr=gx_treg(t,12+layer);unsigned rows=(yr&3)+1,cols=(xr&3)+1,row=(yr>>3)&3,col=(xr>>3)&3;
 int dx=(int16_t)gx_treg(t,20+layer),dy=(int16_t)gx_treg(t,16+layer),pad=((int)width-384)/2;static const int offs[4]={-29,-27,-26,-24};
 unsigned mode=(gx_treg(t,5)>>(layer*2))&3,bank=gx_treg(t,24);bank=((bank>>1)&12)|(bank&3);
 unsigned fbits=(gx_treg(t,3)>>6)&3;static const unsigned shifts[4]={6,4,2,0},masks[4]={63,15,3,0},masks2[4]={0,48,60,63};
 for(unsigned y=0;y<224;y++){
  unsigned sy=(unsigned)((int)y+17+dy)&(rows*256-1);int sxdelta=dx;
  if(mode==0||mode==2){unsigned line=mode==2?(sy&~7u):sy;unsigned index=(layer*0x800+2+4*(line&511))&8191;sxdelta=(int16_t)gx_be16(t->ram[bank]+index);}
  /* TTL pages include opaque masks just outside the original viewport.
     Keep these screen-space layers in their original bounds; PSAC and
     gameplay sprites use the full extended source coordinates. */
  for(unsigned x=(unsigned)pad;x<width-(unsigned)pad;x++){
   unsigned sx=(unsigned)((int)x-pad+sxdelta-offs[layer])&(cols*512-1);unsigned page=(((row+sy/256)&3)*4)+((col+sx/512)&3);unsigned index=((sy%256)/8*64+(sx%512)/8)*4;
   const uint8_t *entry=t->ram[page]+index;unsigned attr=gx_be16(entry),code=gx_be16(entry+2);code=((unsigned)m[0xd44000+(code>>13)]<<13)|(code&8191);
   unsigned flip=((gx_treg(t,1)>>(layer*2))&3)&((attr>>shifts[fbits])&3);unsigned px=sx&7,py=sy&7;if(flip&1)px=7-px;if(flip&2)py=7-py;
   unsigned pen=gx_ttl_pen(r->ttl,code,px,py);if(!pen)continue;unsigned color=(attr&masks[fbits])|((attr>>2)&masks2[fbits]);unsigned von=(gx_mixreg(m,34)>>(layer*2))&3;color=(color&15)|(((color>>4)&von)<<4)|(gx_mixreg(m,23+layer)<<6);
   uint32_t rgb=gx_color(pal,color*16+pen);if(relocate)r->hud_layer[y*384+x-(unsigned)pad]=rgb;else r->image[y*width+x]=rgb;r->tile_pixels++;
  }
 }
 if(relocate)gx_hud_compose(r,layer);
}
static inline unsigned gx_sprite_priority(const uint8_t *m,unsigned attr){unsigned op=gx_be16(m+0xd4a01c),mode=op&7;if(mode>4)mode=4;static const unsigned masks[5]={15,14,12,8,0},shifts[5]={4,5,6,7,8};unsigned c18=((attr&255)<<shifts[mode])|(((op>>8)&masks[mode])<<12),port=m[0xd58001];if(port&4)c18&=0x3fff;else if(!(port&8))c18=(c18&0x3fff)|((attr<<6)&0xc000);unsigned on=gx_mixreg(m,19);return ((c18>>8)&~on)|(gx_mixreg(m,15)&on);}
/* The quarter panel carries a full-screen dimming object (93/93 frames
   in the V049 fixture). Suppress that object to keep the panel legible. */
static inline int gx_stats_veil(const uint8_t *m,const uint8_t *sprite){
 return gx_mixreg(m,45)==0x3f && (gx_be16(sprite)&0xff00)==0xcf00 &&
        gx_be16(sprite+2)==0 && gx_be16(sprite+8)==0x10 &&
        gx_be16(sprite+10)==0x10 && gx_be16(sprite+12)==0x400;
}
/* A full-shadow object uses SHAD1_PRI unless OBJSET2 selects
   the solid-object priority. This keeps foreground TTL above shadows. */
static inline unsigned gx_sprite_draw_priority(const uint8_t *m,unsigned attr){
 unsigned opset=gx_be16(m+0xd4a01c);
 if((attr&0xc00)==0x400&&!(m[0xd48005]&0x20)&&!(opset&0x20))
  return gx_mixreg(m,37);
 return gx_sprite_priority(m,attr);
}
/* K053247 depth is independent of the mixer priority used to order draws. */
static inline unsigned gx_sprite_depth(const uint8_t *m,unsigned flags){
 unsigned z=flags&255;
 return gx_be16(m+0xd4a01c)&16?255-z:z;
}
static inline int gx_sprite_depth_write(uint8_t *depth,unsigned z){
 if(*depth<z)return 0;
 *depth=(uint8_t)z;
 return 1;
}
static inline void gx_render_sprite(GXRenderer *r,const uint8_t *m,const uint8_t *ram,const uint8_t *pal,unsigned width,unsigned offset){
 static const unsigned xo[8]={0,1,4,5,16,17,20,21},yo[8]={0,2,8,10,32,34,40,42};const uint8_t *p=ram+offset;
 unsigned flags=gx_be16(p),code=gx_be16(p+2),attr=gx_be16(p+12),size=(flags>>8)&15,w=1u<<(size&3),h=1u<<(size>>2);
 unsigned banks=gx_be16(m+0xd4a018+(code>>15)*2),bank=(code&0x4000)?(banks>>8)&15:banks&15;code=(bank<<14)|(code&16383);
 unsigned xa=(code&1)|((code>>1)&2)|((code>>2)&4),ya=((code>>1)&1)|((code>>2)&2)|((code>>3)&4);code&=~63u;
 int fx=!!(flags&0x1000),fy=!!(flags&0x2000),mx=!!(attr&0x4000),my=!!(attr&0x8000);if(mx)fx=0;
 unsigned zy=gx_be16(p+8)&1023,zx=(flags&0x4000)?zy:gx_be16(p+10)&1023;zy=zy?(0x400000+(zy>>1))/zy:0x800000;zx=zx?(0x400000+(zx>>1))/zx:0x800000;
 int ox=gx_be16(p+6)&1023,oy=gx_be16(p+4)&1023;unsigned obj1=m[0xd48005],op=gx_be16(m+0xd4a01c);if(obj1&1){ox=-ox;if(!mx)fx=!fx;}if(obj1&2){oy=-oy;if(!my)fy=!fy;}
 int wrap=(op&0x40)?512:1024;ox=((ox-81)-(int16_t)gx_be16(m+0xd48000))&(wrap-1);oy=(-(oy+23)-(int16_t)gx_be16(m+0xd48002))&(wrap-1);if(ox>=wrap-(wrap==512?64:384))ox-=wrap;if(oy>=wrap-(wrap==512?128:512))oy-=wrap;
 ox-=(int)(zx*w)>>13;oy-=(int)(zy*h)>>13;ox+=((int)width-384)/2;oy-=16;
 unsigned cmode=op&7;if(cmode>4)cmode=4;static const unsigned coremask[5]={15,14,12,8,0},coreshift[5]={4,5,6,7,8};unsigned shift=coreshift[cmode],c18=((attr&255)<<shift)|(((op>>8)&coremask[cmode])<<12),wrport2=m[0xd58001];if(wrport2&4)c18&=0x3fff;else if(!(wrport2&8))c18=(c18&0x3fff)|((attr<<6)&0xc000);
 unsigned z=gx_sprite_depth(m,flags);
 unsigned on=(gx_mixreg(m,19)<<8)|255,color=((((gx_mixreg(m,27)&7)<<10)&~on)|(c18&on))>>shift;
 for(unsigned ty=0;ty<h;ty++)for(unsigned tx=0;tx<w;tx++){
  int sx=ox+(int)((zx*tx+2048)>>12),sy=oy+(int)((zy*ty+2048)>>12);int dw=ox+(int)((zx*(tx+1)+2048)>>12)-sx,dh=oy+(int)((zy*(ty+1)+2048)>>12)-sy;if(dw<=0||dh<=0||sx>=(int)width||sy>=224||sx+dw<=0||sy+dh<=0)continue;
  unsigned cx=fx?w-1-tx:tx,cy=fy?h-1-ty:ty;int fpx=fx,fpy=fy;if(mx){fpx=(!fx)^((tx*2)<w);cx=fpx?w-1-tx:tx;}if(my){fpy=(!fy)^((ty*2)>=h);cy=fpy?h-1-ty:ty;}unsigned tile=code+xo[(cx+xa)&7]+yo[(cy+ya)&7];
  int y0=sy<0?0:sy,y1=sy+dh>224?224:sy+dh,x0=sx<0?0:sx,x1=sx+dw>(int)width?(int)width:sx+dw;
  for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){unsigned px=(unsigned)(x-sx)*16/(unsigned)dw,py=(unsigned)(y-sy)*16/(unsigned)dh;if(fpx)px=15-px;if(fpy)py=15-py;unsigned pen=gx_sprite_pen(r->sprites,tile,px,py);if(pen){if(((attr&0xc00)==0x400&&!(m[0xd48005]&0x20))||(pen==63&&(attr&0xc00))){uint32_t old=r->image[y*width+(unsigned)x];r->image[y*width+(unsigned)x]=((old&0xfefefe)>>1);}else if(gx_sprite_depth_write(&r->sprite_depth[y*width+(unsigned)x],z)){r->image[y*width+(unsigned)x]=gx_color(pal,color*64+pen);}r->sprite_pixels++;}}
 }
}
typedef struct {unsigned key,kind,index;} GXDraw;
static int gx_draw_compare(const void *pa,const void *pb){unsigned a=((const GXDraw*)pa)->key,b=((const GXDraw*)pb)->key;return a>b?-1:a<b?1:0;}
static inline void gx_renderer_frame_bank(GXRenderer *r,const GXBoard *b,const uint8_t *m,unsigned width,unsigned bank){
 const uint8_t *pal=m+(bank?0xea0000:0xe80000);unsigned disp=gx_mixreg(m,45);uint32_t bg=((gx_be16(m+0xd80000)&255)<<16)|gx_be16(m+0xd80002);for(unsigned i=0;i<width*224;i++)r->image[i]=bg;
 memset(r->sprite_depth,255,width*224);
 GXDraw list[261];unsigned count=0;static const unsigned layer_reg[5]={7,10,13,14,16};
 for(unsigned layer=0;layer<5;layer++)if(layer==4?disp!=0:(disp&(1u<<layer))){GXDraw d={gx_mixreg(m,layer_reg[layer])<<24,layer,0};list[count++]=d;}
 if(disp&16)for(unsigned i=0;i<256;i++){const uint8_t *s=m+0xd20000+(bank?0x1000:0)+i*16;unsigned flags=gx_be16(s),attr=gx_be16(s+12);if(!(flags&0x8000)||gx_stats_veil(m,s))continue;unsigned sp=gx_sprite_draw_priority(m,attr);unsigned z=gx_sprite_depth(m,flags);GXDraw d={(sp<<24)|(z<<16)|i,5,(bank?0x1000:0)+i*16};list[count++]=d;}
 qsort(list,count,sizeof list[0],gx_draw_compare);
 for(unsigned i=0;i<count;i++){GXDraw *d=&list[i];if(d->kind==5)gx_render_sprite(r,m,m+0xd20000,pal,width,d->index);else if(d->kind==4)gx_render_terrain(r,m,pal,width);else gx_render_tile_layer(r,b,m,pal,width,d->kind);}
 r->frames++;
}
static inline void gx_renderer_frame(GXRenderer *r,const GXBoard *b,const uint8_t *m,unsigned width){gx_renderer_frame_bank(r,b,m,width,m[0xe40000]&1);}
#endif
