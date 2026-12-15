#include "gx_renderer.h"
static GXBoard board;
static GXRenderer renderer;
static uint8_t memory[0x1000000];
static int load(const char *folder,const char *name,void *out,size_t bytes){char path[4096];snprintf(path,sizeof path,"%s/%s",folder,name);FILE *f=fopen(path,"rb");if(!f)return 0;size_t n=fread(out,1,bytes,f);fclose(f);return n==bytes;}
int main(int argc,char **argv){if(argc!=4)return 2;if(!load(argv[1],"memory.bin",memory,sizeof memory)||!load(argv[1],"tile_pages.bin",board.tiles.ram,sizeof board.tiles.ram)||!gx_renderer_init(&renderer,argv[2]))return 2;memcpy(board.tiles.regs,memory+0xd40000,64);gx_renderer_frame(&renderer,&board,memory,384);FILE *f=fopen(argv[3],"wb");if(!f)return 2;size_t n=fwrite(renderer.image,4,384*224,f);fclose(f);printf("GX_RENDER pixels=%zu tile=%llu sprite=%llu terrain=%llu\n",n,(unsigned long long)renderer.tile_pixels,(unsigned long long)renderer.sprite_pixels,(unsigned long long)renderer.terrain_pixels);return n==384*224?0:3;}
