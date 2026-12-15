/* Native GX PSAC2 terrain raster prototype.
   Input: private reference device state + user's tile ROM, never screenshots.
   This is a layer renderer, not a playable game or the final GX mixer.
   Projection policy follows V104: extend sample coordinates; keep centre exact.
*/
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t tiles[0x200000],map[0x8000],control[32],lines[0x1000],palette[0x8000];
static uint16_t be16(const uint8_t *p){return (uint16_t)((p[0]<<8)|p[1]);}
static uint32_t be32(const uint8_t *p){return ((uint32_t)be16(p)<<16)|be16(p+2);}
static int16_t reg(const uint8_t *p,unsigned i){return (int16_t)be16(p+2*(i^1));}
static int64_t floor_div(int64_t v,int64_t d){return v/d-((v%d)<0);}
static int read_file(const char *folder,const char *name,uint8_t *p,size_t size){char path[4096];snprintf(path,sizeof path,"%s/%s",folder,name);FILE *f=fopen(path,"rb");if(!f)return 0;size_t n=fread(p,1,size,f);int c=fgetc(f);fclose(f);return n==size&&c==EOF;}
static uint32_t pen(int64_t u,int64_t v){
 /* GP uses 13-bit source coordinates with a linear 2048-pixel pitch.
    Preserve the verified linear-address behaviour before applying bounds. */
 uint64_t address=((uint64_t)v&0x1fff)*2048+((uint64_t)u&0x1fff);
 if(address>=2048u*2048u)return 0;
 u=(int64_t)(address%2048);v=(int64_t)(address/2048);
 unsigned tx=(unsigned)u/16,ty=(unsigned)v/16,px=(unsigned)u%16,py=(unsigned)v%16;
 unsigned entry=be16(map+2*(tx*128+ty));
 if(entry&0x4000){px=15-px;}if(entry&0x8000){py=15-py;}
 unsigned index=(entry&0x1fff)*256+px*16+py;
 unsigned value=tiles[index];if(!value)return 0;
 unsigned pal=0x1800+((entry>>13)&1)*256+value;
 return be32(palette+4*pal)&0xffffff;
}
static void render(uint32_t *out,unsigned width){
 int pad=((int)width-384)/2;unsigned c[16];for(unsigned i=0;i<16;i++)c[i]=(uint16_t)reg(control,i);
 for(int y=0;y<224;y++){
  /* The GX GP copy stage writes its first sample one destination row down. */
  int yy=y+15;int64_t sx,sy,dx,dy;
  if(c[7]&0x40){const uint8_t *l=lines+((yy+1)&511)*8;sx=256*(int64_t)(int16_t)(reg(l,0)+c[0]);sy=256*(int64_t)(int16_t)(reg(l,1)+c[1]);dx=reg(l,2);dy=reg(l,3);if(c[6]&0x8000)dx*=256;if(c[6]&0x80)dy*=256;}
  else{int64_t ix=(int16_t)c[2],iy=(int16_t)c[3];dx=(int16_t)c[4];dy=(int16_t)c[5];if(c[6]&0x4000){ix*=256;iy*=256;}if(c[6]&0x40){dx*=256;dy*=256;}sx=256*(int64_t)(int16_t)c[0]+(yy+1)*ix;sy=256*(int64_t)(int16_t)c[1]+(yy+1)*iy;}
  sx+=(36-pad)*dx;sy+=(36-pad)*dy;
  for(unsigned x=0;x<width;x++,sx+=dx,sy+=dy)out[y*width+x]=pen(floor_div(sx,2048),floor_div(sy,2048));
 }
}
static void le16(FILE *f,unsigned v){fputc(v&255,f);fputc((v>>8)&255,f);}
static void le32(FILE *f,unsigned v){le16(f,v);le16(f,v>>16);}
static int bmp(const char *path,const uint32_t *data,unsigned source_width,unsigned width,unsigned height){
 FILE *f=fopen(path,"wb");if(!f)return 0;unsigned pitch=(width*3+3)&~3u,size=54+pitch*height;
 fputs("BM",f);le32(f,size);le32(f,0);le32(f,54);le32(f,40);le32(f,width);le32(f,height);le16(f,1);le16(f,24);le32(f,0);le32(f,pitch*height);le32(f,2835);le32(f,2835);le32(f,0);le32(f,0);
 for(int y=(int)height-1;y>=0;y--){unsigned sy=(unsigned)y*224/height;for(unsigned x=0;x<width;x++){unsigned sx=x*source_width/width;uint32_t p=data[sy*source_width+sx];fputc(p&255,f);fputc((p>>8)&255,f);fputc((p>>16)&255,f);}for(unsigned i=width*3;i<pitch;i++)fputc(0,f);}return fclose(f)==0;
}
int main(int argc,char **argv){
 if(argc!=4){fputs("GX native terrain layer prototype. State folder, 4:3 BMP, 16:9 BMP required.\n",stderr);return 2;}
 if(!read_file(argv[1],"terrain_rom.bin",tiles,sizeof tiles)||!read_file(argv[1],"psac.bin",map,sizeof map)||!read_file(argv[1],"ctrl.bin",control,sizeof control)||!read_file(argv[1],"line.bin",lines,sizeof lines)||!read_file(argv[1],"palette.bin",palette,sizeof palette))return 2;
 uint32_t *normal=calloc(384*224,4),*wide=calloc(512*224,4);if(!normal||!wide)return 2;render(normal,384);render(wide,512);
 unsigned mismatch=0,margin_pixels=0;
 for(unsigned y=0;y<224;y++){for(unsigned x=0;x<384;x++)mismatch+=normal[y*384+x]!=wide[y*512+x+64];for(unsigned x=0;x<64;x++)margin_pixels+=wide[y*512+x]!=0;for(unsigned x=448;x<512;x++)margin_pixels+=wide[y*512+x]!=0;}
 printf("GX_TERRAIN_NATIVE center_mismatches=%u extended_nonzero_pixels=%u source_4_3=384x224 source_16_9=512x224 screenshots_used=0\n",mismatch,margin_pixels);
 int ok=bmp(argv[2],normal,384,768,576)&&bmp(argv[3],wide,512,1024,576);free(normal);free(wide);return ok&&!mismatch?0:3;
}
