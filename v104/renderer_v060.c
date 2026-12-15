#include "renderer_v029.h"
#include <string.h>
static unsigned be16(const uint8_t *p){return ((unsigned)p[0]<<8)|p[1];}
static int s16(unsigned v){v&=65535;return v>=32768?(int)v-65536:(int)v;}
static int64_t floor_div(int64_t v,int64_t d){return v/d-((v%d)<0);}
static int mod(int v,int d){int r=v%d;return r<0?r+d:r;}
static unsigned nibble(const uint8_t *p,unsigned code,unsigned x,unsigned y,unsigned stride){unsigned v=p[code*stride*stride/2+y*stride/2+x/2];return x&1?v&15:v>>4;}
static unsigned sprite_pen(const uint8_t *rom,unsigned code,unsigned x,unsigned y){size_t off=(code&65535)*128+y*8+(x/8)*4;unsigned bit=7-x%8,p=0;for(unsigned i=0;i<4;i++)p|=((rom[off+i]>>bit)&1)<<i;return p;}
static unsigned offset(unsigned x,unsigned y){unsigned v=0;for(unsigned i=0;i<3;i++)v|=((x>>i)&1)<<(2*i)|((y>>i)&1)<<(2*i+1);return v;}
static int64_t scale(unsigned v){v&=1023;return v?(0x400000+v/2)/v:0x800000;}
static void terrain_draw(uint16_t *layer,const uint8_t *vram,const uint8_t *rom,const uint8_t *line,const uint8_t *ctrl){
 unsigned c[16];for(unsigned i=0;i<16;i++)c[i]=be16(ctrl+2*i);
 for(int y=0;y<RG_H;y++){
  int yy=y+24-9;int64_t sx,sy,dx,dy;
  if(c[7]&64){const uint8_t *p=line+(yy&511)*8;sx=256*s16(be16(p)+c[0]);sy=256*s16(be16(p+2)+c[1]);dx=s16(be16(p+4))*((c[6]&0x8000)?256:1);dy=s16(be16(p+6))*((c[6]&0x80)?256:1);}
  else{int ls=(c[6]&0x4000)?256:1,hs=(c[6]&64)?256:1;sx=256*s16(c[0])+(int64_t)yy*s16(c[2])*ls;sy=256*s16(c[1])+(int64_t)yy*s16(c[3])*ls;dx=s16(c[4])*hs;dy=s16(c[5])*hs;}
  sx+=54*dx;sy+=54*dy;
  for(int x=0;x<RG_W;x++,sx+=dx,sy+=dy){int64_t u=floor_div(sx,2048),v=floor_div(sy,2048);if(u<0||v<0||u>=2048||v>=2048)continue;const uint8_t *p=vram+4*(v/16*128+u/16);unsigned a=be16(p),code=be16(p+2),tx=(unsigned)u%16,ty=(unsigned)v%16;unsigned pen=nibble(rom,code&0x3fff,code&0x4000?15-tx:tx,code&0x8000?15-ty:ty,16);if(pen)layer[y*RG_W+x]=(uint16_t)(16*(0x10+(a&15))+pen);}
 }
}
static void text_draw(uint16_t *layer,const uint8_t *vram,const uint8_t *rom){for(unsigned y=0;y<RG_H;y++)for(unsigned x=0;x<RG_W;x++){unsigned sy=y+24,sx=x+88,i=(sy/8*64+sx/8)*4,attr=vram[i+1],code=((attr&15)<<8)|vram[i+3];unsigned p=nibble(rom,code,sx%8,sy%8,8);if(p)layer[y*RG_W+x]=(uint16_t)((attr>>4)*16+p);}}
static int cliplo(int x){return x<0?0:x;}
static int cliphi(int x,int lim){return x>lim?lim:x;}
static void sprite_draw(uint16_t *layer,const uint8_t *dma,const uint8_t *rom,const uint8_t *reg,const uint8_t *objset){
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
  if(y>=wrap-(wrap==512?128:512))y-=wrap;
  x-=8+(int)(dx*nx/8192)+88;y-=15+(int)(dy*ny/8192)+24;
  unsigned bx=0,by=0,base=code&~63u;for(unsigned j=0;j<3;j++){bx|=((code>>(2*j))&1)<<j;by|=((code>>(2*j+1))&1)<<j;}
  for(unsigned ty=0;ty<ny;ty++){int y0=y+(int)((dy*ty+2048)/4096),y1=y+(int)((dy*(ty+1)+2048)/4096);if(y1<=0||y0>=RG_H||y1<=y0)continue;int flipy=my?(!fy)^(2*ty>=ny):fy;unsigned sy=flipy?ny-1-ty:ty;
   for(unsigned tx=0;tx<nx;tx++){int x0=x+(int)((dx*tx+2048)/4096),x1=x+(int)((dx*(tx+1)+2048)/4096);if(x1<=0||x0>=RG_W||x1<=x0)continue;int flipx=mx?(!fx)^(2*tx<nx):fx;unsigned sx=flipx?nx-1-tx:tx,tile=base+offset((bx+sx)&7,(by+sy)&7);
    for(int py=cliplo(y0);py<cliphi(y1,RG_H);py++){unsigned ty2=(unsigned)((py-y0)*16/(y1-y0));if(flipy)ty2=15-ty2;
     for(int px=cliplo(x0);px<cliphi(x1,RG_W);px++){unsigned tx2=(unsigned)((px-x0)*16/(x1-x0));if(flipx)tx2=15-tx2;unsigned pen=sprite_pen(rom,tile,tx2,ty2);if(pen&&!(pen==15&&(attr&0xc00)))layer[py*RG_W+px]=(uint16_t)((0x20|(attr&31))*16+pen);}
    }
   }
  }
 }
}
int rg_render(const uint8_t *state,size_t size,const uint8_t *terrain,const uint8_t *sprites,const uint8_t *text,uint8_t *rgb){
 if(!state||!terrain||!sprites||!text||!rgb||size!=RG_FRAME_BYTES||memcmp(state,"RGV10",5)||memcmp(state+RG_PREFIX,"EXT11",5))return 0;
 const uint8_t *e=state+RG_PREFIX+5,*sys=e+0x20820,*pal=state+5;
 /* Distinguish uncovered backdrop from real palette entries. */
 uint16_t layer[RG_PIXELS];
 for(unsigned i=0;i<RG_PIXELS;i++)layer[i]=UINT16_MAX;
 if(sys[8]&0x40){sprite_draw(layer,state+RG_PREFIX-0x1000,sprites,e+0x20850,e+0x20840);terrain_draw(layer,e,terrain,e+0x20000,e+0x20800);}
 else{terrain_draw(layer,e,terrain,e+0x20000,e+0x20800);sprite_draw(layer,state+RG_PREFIX-0x1000,sprites,e+0x20850,e+0x20840);}
 text_draw(layer,state+5+0x1000,text);
 for(unsigned i=0;i<RG_PIXELS;i++){unsigned v=layer[i]==UINT16_MAX?0:be16(pal+2*layer[i]);for(unsigned k=0;k<3;k++){unsigned c=(v>>(5*k))&31;rgb[3*i+k]=(uint8_t)((c<<3)|(c>>2));}}
 return 1;
}
