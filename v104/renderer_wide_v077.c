#include "renderer_wide_v065.h"
#include "renderer_wide_v067.h"
#include <string.h>
#include <stdlib.h>
#include "sprite_trace_v068.h"
#include "crowd_projection_v070.h"
static unsigned be16(const uint8_t *p){return ((unsigned)p[0]<<8)|p[1];}
static int s16(unsigned v){v&=65535;return v>=32768?(int)v-65536:(int)v;}
static int64_t floor_div(int64_t v,int64_t d){return v/d-((v%d)<0);}
static int mod(int v,int d){int r=v%d;return r<0?r+d:r;}
static unsigned nibble(const uint8_t *p,unsigned code,unsigned x,unsigned y,unsigned stride){unsigned v=p[code*stride*stride/2+y*stride/2+x/2];return x&1?v&15:v>>4;}
static unsigned sprite_pen(const uint8_t *rom,unsigned code,unsigned x,unsigned y){size_t off=(code&65535)*128+y*8+(x/8)*4;unsigned bit=7-x%8,p=0;for(unsigned i=0;i<4;i++)p|=((rom[off+i]>>bit)&1)<<i;return p;}
static unsigned offset(unsigned x,unsigned y){unsigned v=0;for(unsigned i=0;i<3;i++)v|=((x>>i)&1)<<(2*i)|((y>>i)&1)<<(2*i+1);return v;}
static int64_t scale(unsigned v){v&=1023;return v?(0x400000+v/2)/v:0x800000;}
static void terrain_draw(uint16_t *layer,const uint8_t *vram,const uint8_t *rom,const uint8_t *line,const uint8_t *ctrl,unsigned extend,uint16_t *backdrop,uint16_t *owner){
 unsigned c[16];for(unsigned i=0;i<16;i++)c[i]=be16(ctrl+2*i);
 for(int y=0;y<RG_H;y++){
  int yy=y+24-9;int64_t sx,sy,dx,dy;
  if(c[7]&64){const uint8_t *p=line+(yy&511)*8;sx=256*s16(be16(p)+c[0]);sy=256*s16(be16(p+2)+c[1]);dx=s16(be16(p+4))*((c[6]&0x8000)?256:1);dy=s16(be16(p+6))*((c[6]&0x80)?256:1);}
  else{int ls=(c[6]&0x4000)?256:1,hs=(c[6]&64)?256:1;sx=256*s16(c[0])+(int64_t)yy*s16(c[2])*ls;sy=256*s16(c[1])+(int64_t)yy*s16(c[3])*ls;dx=s16(c[4])*hs;dy=s16(c[5])*hs;}
  sx+=54*dx;sy+=54*dy;
  sx-=RG_WIDE_PAD*dx;sy-=RG_WIDE_PAD*dy;
  uint8_t kind[RG_WIDE_W]={0};uint16_t colors[RG_WIDE_W];
  for(int x=0;x<RG_WIDE_W;x++,sx+=dx,sy+=dy){
   int64_t u=floor_div(sx,2048),v=floor_div(sy,2048);if(u<0||v<0||u>=2048||v>=2048){if(extend)kind[x]=3;continue;}
   const uint8_t *p=vram+4*(v/16*128+u/16);unsigned a=be16(p),code=be16(p+2),tx=(unsigned)u%16,ty=(unsigned)v%16;
   unsigned pen=nibble(rom,code&0x3fff,code&0x4000?15-tx:tx,code&0x8000?15-ty:ty,16);
   if(pen){uint16_t col=(uint16_t)(16*(0x10+(a&15))+pen);layer[y*RG_WIDE_W+x]=col;if(owner)owner[y*RG_WIDE_W+x]=0;if(extend&&(code&0x3fff)==1&&pen==2){kind[x]=2;colors[x]=col;}}
   else if(extend&&(code&0x3fff)==0)kind[x]=1;
  }
  /* A projected scanline must start with empty tile 0 and meet four
     consecutive pixels of the same original solid border tile 1.
     Never extend into the original 384px image or across other tiles.
     Keep the fill in a separate backdrop: neither sprites nor HUD are overwritten. */
  if(extend){
   for(int side=0;side<2;side++){
    int start=side?RG_WIDE_W-1:0,step=side?-1:1,n=0;
    /* Tilemap boundary is a second source of transparent pixels. Search for
       the real floor anchor (within 128px), but never paint the 4:3 center.
       Do not widen the old rule for a run made solely of transparent tile 0. */
    int outside=0;
    while(n<2*RG_WIDE_PAD&&(kind[start+step*n]==1||kind[start+step*n]==3)){
     outside|=kind[start+step*n]==3;n++;
    }
    if(!n||(!outside&&n>RG_WIDE_PAD))continue;
    int j=start+step*n;unsigned col=kind[j]==2?colors[j]:UINT16_MAX;int ok=col!=UINT16_MAX;
    for(int k=1;k<4&&ok;k++){int q=j+step*k;if(kind[q]!=2||colors[q]!=col)ok=0;}
    if(ok)for(int k=0;k<n&&k<RG_WIDE_PAD;k++)backdrop[y*RG_WIDE_W+start+step*k]=(uint16_t)col;
   }
  }
 }
}
/* Text HUD occupies a distinct hardware tile layer. Keep central messages centered.
   Move only the known side bands and refuse to split a group across a boundary. */
static unsigned text_pen(const uint8_t *vram,const uint8_t *rom,unsigned x,unsigned y){
 unsigned sy=y+24,sx=x+88,i=(sy/8*64+sx/8)*4,attr=vram[i+1],code=((attr&15)<<8)|vram[i+3];
 unsigned p=nibble(rom,code,sx%8,sy%8,8);return p?(attr>>4)*16+p:0;
}
static int hud_boundary_clear(const uint8_t *vram,const uint8_t *rom,unsigned x,unsigned y0,unsigned y1){
 for(unsigned y=y0;y<y1;y++)for(unsigned dx=x-1;dx<=x;dx++)if(text_pen(vram,rom,dx,y))return 0;
 return 1;
}
/* A long team name may cross x=288. Recognize the paired SCORE label
   masks in the original text tile layer, and require a completely empty
   separation band. Move the entire group, never part of a word. */
static int hud_score_pair(const uint8_t *vram,const uint8_t *rom){
 unsigned ink=0;
 for(unsigned y=8;y<16;y++)for(unsigned x=0;x<40;x++){
  unsigned l=text_pen(vram,rom,x,y),r=text_pen(vram,rom,x+344,y);
  if((l!=0)!=(r!=0))return 0;
  ink+=l!=0;
 }
 if(ink<80||ink>260)return 0;
 for(unsigned y=0;y<40;y++)for(unsigned x=96;x<256;x++)if(text_pen(vram,rom,x,y))return 0;
 return 1;
}
static void text_draw(uint16_t *layer,const uint8_t *vram,const uint8_t *rom,uint16_t *owner,unsigned relocate){
 unsigned right=hud_score_pair(vram,rom)?256u:288u;
 int tl=hud_boundary_clear(vram,rom,96,0,40),tr=hud_boundary_clear(vram,rom,right,0,40);
 int bl=hud_boundary_clear(vram,rom,168,176,RG_H),br=hud_boundary_clear(vram,rom,208,176,RG_H);
 for(unsigned y=0;y<RG_H;y++)for(unsigned x=0;x<RG_VISIBLE_W;x++){
  unsigned p=text_pen(vram,rom,x,y),dest=x+RG_WIDE_PAD;if(!p)continue;
  if(relocate&&((y<40&&tl&&x<96)||(y>=176&&bl&&x<168)))dest=x;
  else if(relocate&&((y<40&&tr&&x>=right)||(y>=176&&br&&x>=208)))dest=x+2*RG_WIDE_PAD;
  layer[y*RG_WIDE_W+dest]=(uint16_t)p;if(owner)owner[y*RG_WIDE_W+dest]=0;
 }
}
static int cliplo(int x){return x<0?0:x;}
static int cliphi(int x,int lim){return x>lim?lim:x;}
static void sprite_draw(uint16_t *layer,const uint8_t *dma,const uint8_t *rom,const uint8_t *reg,const uint8_t *objset,unsigned projected,RGSpriteTrace *trace,uint16_t *owner,unsigned margins_only){
 unsigned order[256],count=0,opset=be16(objset+12);int ascending=!!(opset&16);
 for(unsigned i=0;i<256;i++)if(dma[i*16]&128){unsigned key=(dma[i*16+1]<<8)|i,j=count;while(j){unsigned old=order[j-1],k=(dma[old*16+1]<<8)|old;if(ascending?k<=key:k>=key)break;order[j]=old;j--;}order[j]=i;count++;}
 for(unsigned i=0;i<count;i++){
  const uint8_t *p=dma+16*order[i];unsigned flags=be16(p),code=be16(p+2),attr=be16(p+12);RGSpriteTrace *t=trace?&trace[order[i]]:NULL;if(t){t->active=1;t->flags=flags;t->code=code;t->attr=attr;t->raw_x=be16(p+6);t->raw_y=be16(p+4);t->status=1;}if(attr&0x3000)continue;
  int x=be16(p+6)&1023,y=be16(p+4)&1023;unsigned nx=1u<<((flags>>8)&3),ny=1u<<((flags>>10)&3);int64_t dx=scale(be16(p+(flags&0x4000?8:10))),dy=scale(be16(p+8));int fx=!!(flags&0x1000),fy=!!(flags&0x2000),mx=!!(attr&0x4000),my=!!(attr&0x8000);
  if(mx)fx=0;
  if(reg[5]&8){dx/=2;x=x/2+1;}
  if(reg[5]&1){x=-x;if(!mx)fx=!fx;}
  if(reg[5]&2){y=-y;if(!my)fy=!fy;}
  int wrap=opset&0x40?512:1024;x=mod(x-s16(be16(reg)),wrap);y=mod(-y-s16(be16(reg+2)),wrap);
  if(x>=wrap-(wrap==512?64:384))x-=wrap;
  /* In gameplay the scenery projector writes signed word coordinates before
     the hardware masks them to 10 bits. Keep that information for expanded
     scenery: otherwise remote objects can wrap onto the opposite sideline.
     Only use this in the normal 1024-coordinate, non-flipped mode. */
  if(projected&&wrap==1024&&!(reg[5]&9)&&code>=0x4000u&&code<0x6000u){
   int origin=be16(reg)&1023; if(origin>=512)origin-=1024;
   x=s16(be16(p+6))-origin;
  }
  if(y>=wrap-(wrap==512?128:512))y-=wrap;
  x-=8+(int)(dx*nx/8192)+88-RG_WIDE_PAD;y-=15+(int)(dy*ny/8192)+24;
  if(t){t->x=x;t->y=y;t->w=(int)((dx*nx+2048)/4096);t->h=(int)((dy*ny+2048)/4096);t->status=2;}
  unsigned bx=0,by=0,base=code&~63u;for(unsigned j=0;j<3;j++){bx|=((code>>(2*j))&1)<<j;by|=((code>>(2*j+1))&1)<<j;}
  for(unsigned ty=0;ty<ny;ty++){int y0=y+(int)((dy*ty+2048)/4096),y1=y+(int)((dy*(ty+1)+2048)/4096);if(y1<=0||y0>=RG_H||y1<=y0)continue;int flipy=my?(!fy)^(2*ty>=ny):fy;unsigned sy=flipy?ny-1-ty:ty;
   for(unsigned tx=0;tx<nx;tx++){int x0=x+(int)((dx*tx+2048)/4096),x1=x+(int)((dx*(tx+1)+2048)/4096);if(x1<=0||x0>=RG_WIDE_W||x1<=x0)continue;if(t)t->status=3;int flipx=mx?(!fx)^(2*tx<nx):fx;unsigned sx=flipx?nx-1-tx:tx,tile=base+offset((bx+sx)&7,(by+sy)&7);
    for(int py=cliplo(y0);py<cliphi(y1,RG_H);py++){unsigned ty2=(unsigned)((py-y0)*16/(y1-y0));if(flipy)ty2=15-ty2;
     for(int px=cliplo(x0);px<cliphi(x1,RG_WIDE_W);px++){if(margins_only&&px>=RG_WIDE_PAD&&px<RG_WIDE_W-RG_WIDE_PAD)continue;unsigned tx2=(unsigned)((px-x0)*16/(x1-x0));if(flipx)tx2=15-tx2;unsigned pen=sprite_pen(rom,tile,tx2,ty2);if(pen&&!(pen==15&&(attr&0xc00))){layer[py*RG_WIDE_W+px]=(uint16_t)((0x20|(attr&31))*16+pen);if(t){t->plotted++;owner[py*RG_WIDE_W+px]=(uint16_t)(order[i]+1);}}}
    }
   }
  }
 }
}
int rg_render_wide_trace_v077(const uint8_t *state,size_t size,const uint8_t *terrain,const uint8_t *sprites,const uint8_t *text,uint8_t *rgb,unsigned extend,unsigned *filled,unsigned projected,RGSpriteTrace *trace,const uint8_t *crowd,unsigned relocate){
 if(filled)*filled=0;
 if(!state||!terrain||!sprites||!text||!rgb||size!=RG_FRAME_BYTES||memcmp(state,"RGV10",5)||memcmp(state+RG_PREFIX,"EXT11",5))return 0;
 const uint8_t *e=state+RG_PREFIX+5,*sys=e+0x20820,*pal=state+5;
 /* Distinguish uncovered backdrop from real palette entries. */
 uint16_t layer[RG_WIDE_PIXELS],backdrop[RG_WIDE_PIXELS];
 uint16_t *owner=trace?calloc(RG_WIDE_PIXELS,sizeof *owner):NULL;if(trace&&!owner)return 0;if(trace)memset(trace,0,256*sizeof *trace);
 for(unsigned i=0;i<RG_WIDE_PIXELS;i++)layer[i]=backdrop[i]=UINT16_MAX;
 if(sys[8]&0x40){if(crowd)sprite_draw(layer,crowd,sprites,e+0x20850,e+0x20840,1,NULL,NULL,1);sprite_draw(layer,state+RG_PREFIX-0x1000,sprites,e+0x20850,e+0x20840,projected,trace,owner,0);terrain_draw(layer,e,terrain,e+0x20000,e+0x20800,extend,backdrop,owner);}
 else{terrain_draw(layer,e,terrain,e+0x20000,e+0x20800,extend,backdrop,owner);if(crowd)sprite_draw(layer,crowd,sprites,e+0x20850,e+0x20840,1,NULL,NULL,1);sprite_draw(layer,state+RG_PREFIX-0x1000,sprites,e+0x20850,e+0x20840,projected,trace,owner,0);}
 text_draw(layer,state+5+0x1000,text,owner,relocate);
 for(unsigned i=0;i<RG_WIDE_PIXELS;i++){if(layer[i]==UINT16_MAX&&backdrop[i]!=UINT16_MAX){layer[i]=backdrop[i];if(filled)(*filled)++;}unsigned v=layer[i]==UINT16_MAX?0:be16(pal+2*layer[i]);for(unsigned k=0;k<3;k++){unsigned c=(v>>(5*k))&31;rgb[3*i+k]=(uint8_t)((c<<3)|(c>>2));}}
 if(trace){for(unsigned i=0;i<RG_WIDE_PIXELS;i++)if(owner[i])trace[owner[i]-1].visible++;
  for(unsigned i=0;i<256;i++)if(trace[i].plotted)trace[i].status=trace[i].visible?5:4;}
 free(owner);return 1;
}
int rg_render_wide_trace_v070(const uint8_t *state,size_t size,const uint8_t *terrain,const uint8_t *sprites,const uint8_t *text,uint8_t *rgb,unsigned extend,unsigned *filled,unsigned projected,RGSpriteTrace *trace,const uint8_t *crowd){return rg_render_wide_trace_v077(state,size,terrain,sprites,text,rgb,extend,filled,projected,trace,crowd,1);}
int rg_render_wide_trace_v068(const uint8_t *state,size_t size,const uint8_t *terrain,const uint8_t *sprites,const uint8_t *text,uint8_t *rgb,unsigned extend,unsigned *filled,unsigned projected,RGSpriteTrace *trace){return rg_render_wide_trace_v070(state,size,terrain,sprites,text,rgb,extend,filled,projected,trace,NULL);}
int rg_render_wide_v067(const uint8_t *state,size_t size,const uint8_t *terrain,const uint8_t *sprites,const uint8_t *text,uint8_t *rgb,unsigned extend,unsigned *filled,unsigned projected){return rg_render_wide_trace_v068(state,size,terrain,sprites,text,rgb,extend,filled,projected,NULL);}


/* Experimental real raster supersampling: resample the original ROZ tilemap
 * at fractional screen coordinates and draw sprite tiles at enlarged geometry.
 * No image upscaling. Original text pixels are replicated to preserve artwork.
 * Band-parallel raster; static scratch avoids large Windows thread stacks. */
#include "resolution_v077.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <pthread.h>
#include <unistd.h>
#endif
#include <stdio.h>
static uint16_t hd_layer[RG_HD_MAX_PIXELS];
static uint16_t hd_back[RG_WIDE_PIXELS];
static uint16_t hd_native[RG_WIDE_PIXELS];
typedef struct {int64_t sx,sy,dx,dy;} RGLine;
static RGLine hd_line(const unsigned *c,const uint8_t *line,int y){
 int yy=y+24-9;RGLine t;
 if(c[7]&64){const uint8_t *p=line+(yy&511)*8;t.sx=256*s16(be16(p)+c[0]);t.sy=256*s16(be16(p+2)+c[1]);t.dx=s16(be16(p+4))*((c[6]&0x8000)?256:1);t.dy=s16(be16(p+6))*((c[6]&0x80)?256:1);}
 else{int ls=(c[6]&0x4000)?256:1,hs=(c[6]&64)?256:1;t.sx=256*s16(c[0])+(int64_t)yy*s16(c[2])*ls;t.sy=256*s16(c[1])+(int64_t)yy*s16(c[3])*ls;t.dx=s16(c[4])*hs;t.dy=s16(c[5])*hs;}
 t.sx+=(54-RG_WIDE_PAD)*t.dx;t.sy+=(54-RG_WIDE_PAD)*t.dy;return t;
}
static int64_t hd_abs(int64_t x){return x<0?-x:x;}
static void terrain_draw_hd(uint16_t *layer,const uint8_t *vram,const uint8_t *rom,const uint8_t *line,const uint8_t *ctrl,int n,int first,int end){
 unsigned c[16];for(unsigned i=0;i<16;i++)c[i]=be16(ctrl+2*i);
 int w=RG_WIDE_W*n;
 for(int y=first;y<end;y++){
  int row=y/n,fy=y%n;RGLine a=hd_line(c,line,row),b=hd_line(c,line,row<RG_H-1?row+1:row);
  /* Do not interpolate across register discontinuities (scene boundaries,
     wraps, abrupt line changes). Interpolate coherent adjacent transforms. */
  int coherent=hd_abs(b.sx-a.sx)<2048*64&&hd_abs(b.sy-a.sy)<2048*64&&hd_abs(b.dx-a.dx)<2048&&hd_abs(b.dy-a.dy)<2048;
  if(!coherent)fy=0;
  int64_t sx=(a.sx*n+(b.sx-a.sx)*fy)*n,sy=(a.sy*n+(b.sy-a.sy)*fy)*n;
  int64_t dx=a.dx*n+(b.dx-a.dx)*fy,dy=a.dy*n+(b.dy-a.dy)*fy,den=2048*n*n;
  int64_t u=floor_div(sx,den),v=floor_div(sy,den),du=floor_div(dx,den),dv=floor_div(dy,den);
  int64_t ru=sx-u*den,rv=sy-v*den,su=dx-du*den,sv=dy-dv*den;
  int64_t prev_u=-1,prev_v=-1;unsigned last_tile=UINT32_MAX,last_attr=0,last_code=0;uint16_t last_col=UINT16_MAX;uint16_t *out=layer+(size_t)y*w;
  for(int x=0;x<w;x++){
   int64_t tx0=u,ty0=v;
   u+=du;ru+=su;if(ru>=den){ru-=den;u++;}
   v+=dv;rv+=sv;if(rv>=den){rv-=den;v++;}
   if(tx0<0||ty0<0||tx0>=2048||ty0>=2048)continue;
   if(tx0!=prev_u||ty0!=prev_v){unsigned tile=(unsigned)(ty0/16*128+tx0/16);if(tile!=last_tile){const uint8_t *p=vram+4*tile;last_attr=be16(p);last_code=be16(p+2);last_tile=tile;}unsigned tx=(unsigned)tx0%16,ty=(unsigned)ty0%16;unsigned pen=nibble(rom,last_code&0x3fff,last_code&0x4000?15-tx:tx,last_code&0x8000?15-ty:ty,16);last_col=pen?(uint16_t)(16*(0x10+(last_attr&15))+pen):UINT16_MAX;prev_u=tx0;prev_v=ty0;}if(last_col!=UINT16_MAX)out[x]=last_col;
  }
 }
}
static void sprite_draw_hd(uint16_t *layer,const uint8_t *dma,const uint8_t *rom,const uint8_t *reg,const uint8_t *objset,unsigned projected,unsigned margins_only,int n,int first,int end){
 unsigned order[256],count=0,opset=be16(objset+12);int ascending=!!(opset&16);
 for(unsigned i=0;i<256;i++)if(dma[i*16]&128){unsigned key=(dma[i*16+1]<<8)|i,j=count;while(j){unsigned old=order[j-1],k=(dma[old*16+1]<<8)|old;if(ascending?k<=key:k>=key)break;order[j]=old;j--;}order[j]=i;count++;}
 for(unsigned i=0;i<count;i++){
  const uint8_t *p=dma+16*order[i];unsigned flags=be16(p),code=be16(p+2),attr=be16(p+12);if(attr&0x3000)continue;
  int x=be16(p+6)&1023,y=be16(p+4)&1023;unsigned nx=1u<<((flags>>8)&3),ny=1u<<((flags>>10)&3);int64_t dx=scale(be16(p+(flags&0x4000?8:10))),dy=scale(be16(p+8));int fx=!!(flags&0x1000),fy=!!(flags&0x2000),mx=!!(attr&0x4000),my=!!(attr&0x8000);
  if(mx)fx=0;
  if(reg[5]&8){dx/=2;x=x/2+1;}
  if(reg[5]&1){x=-x;if(!mx)fx=!fx;}
  if(reg[5]&2){y=-y;if(!my)fy=!fy;}
  int wrap=opset&0x40?512:1024;x=mod(x-s16(be16(reg)),wrap);y=mod(-y-s16(be16(reg+2)),wrap);
  if(x>=wrap-(wrap==512?64:384))x-=wrap;
  /* In gameplay the scenery projector writes signed word coordinates before
     the hardware masks them to 10 bits. Keep that information for expanded
     scenery: otherwise remote objects can wrap onto the opposite sideline.
     Only use this in the normal 1024-coordinate, non-flipped mode. */
  if(projected&&wrap==1024&&!(reg[5]&9)&&code>=0x4000u&&code<0x6000u){
   int origin=be16(reg)&1023; if(origin>=512)origin-=1024;
   x=s16(be16(p+6))-origin;
  }
  if(y>=wrap-(wrap==512?128:512))y-=wrap;
  x-=8+(int)(dx*nx/8192)+88-RG_WIDE_PAD;y-=15+(int)(dy*ny/8192)+24;
  x*=n;y*=n;
  /* Reject sprites wholly outside the band before tile decoding. */
  if(y>=end||y+(int)((dy*ny*n+2048)/4096)<=first)continue;
  unsigned bx=0,by=0,base=code&~63u;for(unsigned j=0;j<3;j++){bx|=((code>>(2*j))&1)<<j;by|=((code>>(2*j+1))&1)<<j;}
  for(unsigned ty=0;ty<ny;ty++){int y0=y+(int)((dy*ty*n+2048)/4096),y1=y+(int)((dy*(ty+1)*n+2048)/4096);if(y1<=first||y0>=end||y1<=y0)continue;int flipy=my?(!fy)^(2*ty>=ny):fy;unsigned sy=flipy?ny-1-ty:ty;
   for(unsigned tx=0;tx<nx;tx++){int x0=x+(int)((dx*tx*n+2048)/4096),x1=x+(int)((dx*(tx+1)*n+2048)/4096);if(x1<=0||x0>=(RG_WIDE_W*n)||x1<=x0)continue;int flipx=mx?(!fx)^(2*tx<nx):fx;unsigned sx=flipx?nx-1-tx:tx,tile=base+offset((bx+sx)&7,(by+sy)&7);
    int yl=cliplo(y0),yh=cliphi(y1,RG_H*n);if(yl<first)yl=first;if(yh>end)yh=end;if(yl>=yh)continue;
    int xl=cliplo(x0),xh=cliphi(x1,RG_WIDE_W*n);int cuts[17];for(int k=0;k<=16;k++)cuts[k]=x0+(k*(x1-x0)+15)/16;
    for(int py=yl;py<yh;py++){unsigned ty2=(unsigned)((py-y0)*16/(y1-y0));if(flipy)ty2=15-ty2;uint16_t *row=layer+(size_t)py*RG_WIDE_W*n;
     for(unsigned k=0;k<16;k++){int lo=cuts[k]>xl?cuts[k]:xl,hi=cuts[k+1]<xh?cuts[k+1]:xh;if(lo>=hi)continue;unsigned pen=sprite_pen(rom,tile,flipx?15-k:k,ty2);if(!pen||(pen==15&&(attr&0xc00)))continue;uint16_t col=(uint16_t)((0x20|(attr&31))*16+pen);
      if(!margins_only){for(int px=lo;px<hi;px++)row[px]=col;}else{int left=hi<RG_WIDE_PAD*n?hi:RG_WIDE_PAD*n,right=lo>(RG_WIDE_W-RG_WIDE_PAD)*n?lo:(RG_WIDE_W-RG_WIDE_PAD)*n;for(int px=lo;px<left;px++)row[px]=col;for(int px=right;px<hi;px++)row[px]=col;}
     }
    }
   }
  }
 }
}

/* Each band owns its rows for clearing, terrain, sprites and final output.
   Native HUD/backdrop and input state are immutable until all bands finish. */
#include "hd_policy_v077.h"
 typedef struct {const uint8_t *state,*e,*terrain,*sprites,*crowd;uint8_t *rgb;uint32_t *packed;const uint8_t (*colors)[3];const uint32_t *packed_colors;unsigned projected,outw,ox;int n,first,end;} RGHDBand;
static void hd_band(RGHDBand *j){
 int n=j->n,w=RG_WIDE_W*n;const uint8_t *e=j->e;
 memset(hd_layer+(size_t)j->first*w,255,(size_t)(j->end-j->first)*w*sizeof *hd_layer);
 if(e[0x20820+8]&0x40){if(j->crowd)sprite_draw_hd(hd_layer,j->crowd,j->sprites,e+0x20850,e+0x20840,1,1,n,j->first,j->end);sprite_draw_hd(hd_layer,j->state+RG_PREFIX-0x1000,j->sprites,e+0x20850,e+0x20840,j->projected,0,n,j->first,j->end);terrain_draw_hd(hd_layer,e,j->terrain,e+0x20000,e+0x20800,n,j->first,j->end);}
 else{terrain_draw_hd(hd_layer,e,j->terrain,e+0x20000,e+0x20800,n,j->first,j->end);if(j->crowd)sprite_draw_hd(hd_layer,j->crowd,j->sprites,e+0x20850,e+0x20840,1,1,n,j->first,j->end);sprite_draw_hd(hd_layer,j->state+RG_PREFIX-0x1000,j->sprites,e+0x20850,e+0x20840,j->projected,0,n,j->first,j->end);}
 for(int y=j->first;y<j->end;y++){
  unsigned nr=(unsigned)(y/n)*RG_WIDE_W+j->ox/n;const uint16_t *layer=hd_layer+(size_t)y*w+j->ox;uint8_t *dst=j->rgb+(size_t)y*j->outw*3;uint32_t *packed=j->packed?j->packed+(size_t)y*j->outw:NULL;
  for(unsigned x=0;x<j->outw/(unsigned)n;x++){unsigned hud=hd_native[nr+x],back=hd_back[nr+x];for(int k=0;k<n;k++,layer++,dst+=3){unsigned col=hud==UINT16_MAX?*layer:hud;if(col==UINT16_MAX)col=back;if(col>=0x800)col=0x800;memcpy(dst,j->colors[col],3);if(packed)*packed++=j->packed_colors[col];}}
 }
}
#ifdef _WIN32
/* Persistent native workers; no additional runtime dependency. */
static HANDLE starts[RG_LANES-1],dones[RG_LANES-1],threads[RG_LANES-1];
static RGHDBand jobs[RG_LANES-1];static unsigned workers,initialized;static volatile LONG stop_workers;
static DWORD WINAPI hd_worker(LPVOID arg){unsigned i=(unsigned)(uintptr_t)arg;for(;;){if(WaitForSingleObject(starts[i],INFINITE)!=WAIT_OBJECT_0)return 1;if(InterlockedCompareExchange(&stop_workers,0,0))return 0;hd_band(&jobs[i]);SetEvent(dones[i]);}}
static void hd_shutdown(void){InterlockedExchange(&stop_workers,1);for(unsigned i=0;i<workers;i++)SetEvent(starts[i]);for(unsigned i=0;i<workers;i++){WaitForSingleObject(threads[i],INFINITE);CloseHandle(threads[i]);CloseHandle(starts[i]);CloseHandle(dones[i]);}workers=0;}
static unsigned hd_init(void){if(initialized)return workers+1;initialized=1;SYSTEM_INFO si;GetSystemInfo(&si);unsigned processors=si.dwNumberOfProcessors;DWORD_PTR allowed=0,system_mask=0;if(GetProcessAffinityMask(GetCurrentProcess(),&allowed,&system_mask)&&allowed){processors=0;while(allowed){processors+=(unsigned)(allowed&1);allowed>>=1;}}unsigned lanes=rg_hd_lanes(processors);
 for(unsigned i=0;i+1<lanes;i++){starts[i]=CreateEventA(NULL,FALSE,FALSE,NULL);dones[i]=CreateEventA(NULL,FALSE,FALSE,NULL);if(starts[i]&&dones[i])threads[i]=CreateThread(NULL,0,hd_worker,(LPVOID)(uintptr_t)i,0,NULL);if(!threads[i]){if(starts[i])CloseHandle(starts[i]);if(dones[i])CloseHandle(dones[i]);break;}workers++;}atexit(hd_shutdown);fprintf(stderr,"LIVE_HD_WORKERS lanes=%u\n",workers+1);return workers+1;}
#else
static void *hd_worker(void *arg){hd_band(arg);return NULL;}
static unsigned hd_init(void){long n=sysconf(_SC_NPROCESSORS_ONLN);return rg_hd_lanes(n<1?1u:(unsigned)n);}
#endif
static void hd_dispatch(RGHDBand job,int h,unsigned lanes){
#ifdef _WIN32
 for(unsigned i=0;i+1<lanes;i++){jobs[i]=job;jobs[i].first=(int)i*h/(int)lanes;jobs[i].end=(int)(i+1)*h/(int)lanes;SetEvent(starts[i]);}
 job.first=(int)(lanes-1)*h/(int)lanes;job.end=h;hd_band(&job);if(lanes>1)WaitForMultipleObjects(lanes-1,dones,TRUE,INFINITE);
#else
 RGHDBand jobs[RG_LANES];pthread_t threads[RG_LANES-1];unsigned launched[RG_LANES-1]={0};for(unsigned i=0;i<lanes;i++){jobs[i]=job;jobs[i].first=(int)i*h/(int)lanes;jobs[i].end=(int)(i+1)*h/(int)lanes;if(i+1<lanes)launched[i]=pthread_create(&threads[i],NULL,hd_worker,&jobs[i])==0;if(i+1==lanes||!launched[i])hd_band(&jobs[i]);}for(unsigned i=0;i+1<lanes;i++)if(launched[i])pthread_join(threads[i],NULL);
#endif
}
int rg_render_hd_packed_v077(const uint8_t *state,size_t size,const uint8_t *terrain,const uint8_t *sprites,const uint8_t *text,uint8_t *rgb,unsigned extend,unsigned projected,const uint8_t *crowd,unsigned relocate,unsigned wide,unsigned scale,uint32_t *packed){
 if(scale<2||scale>RG_HD_MAX_SCALE||!state||!terrain||!sprites||!text||!rgb||size!=RG_FRAME_BYTES||memcmp(state,"RGV10",5)||memcmp(state+RG_PREFIX,"EXT11",5))return 0;
 int n=(int)scale,h=RG_H*n;unsigned outw=wide?RG_WIDE_W*scale:RG_W*scale,ox=wide?0:RG_WIDE_PAD*scale;
 const uint8_t *e=state+RG_PREFIX+5,*pal=state+5;
 memset(hd_back,255,sizeof hd_back);memset(hd_native,255,sizeof hd_native);
 if(extend)terrain_draw(hd_native,e,terrain,e+0x20000,e+0x20800,extend,hd_back,NULL);
 memset(hd_native,255,sizeof hd_native);text_draw(hd_native,state+5+0x1000,text,NULL,relocate);
 uint8_t colors[0x801][3];uint32_t packed_colors[0x801];memset(colors[0x800],0,3);packed_colors[0x800]=0;
 for(unsigned j=0;j<0x800;j++){unsigned v=be16(pal+2*j);for(unsigned k=0;k<3;k++){unsigned c=(v>>(5*k))&31;colors[j][k]=(uint8_t)((c<<3)|(c>>2));}}
 for(unsigned j=0;j<0x800;j++)packed_colors[j]=((uint32_t)colors[j][0]<<16)|((uint32_t)colors[j][1]<<8)|colors[j][2];
 RGHDBand job={state,e,terrain,sprites,crowd,rgb,packed,colors,packed_colors,projected,outw,ox,n,0,h};
 unsigned lanes=scale==3?hd_init():1;hd_dispatch(job,h,lanes);return 1;
}

/* RGB-only API retained for diagnostics and equivalence testing. */
int rg_render_hd_v077(const uint8_t *state,size_t size,const uint8_t *terrain,const uint8_t *sprites,const uint8_t *text,uint8_t *rgb,unsigned extend,unsigned projected,const uint8_t *crowd,unsigned relocate,unsigned wide,unsigned scale){return rg_render_hd_packed_v077(state,size,terrain,sprites,text,rgb,extend,projected,crowd,relocate,wide,scale,NULL);}
