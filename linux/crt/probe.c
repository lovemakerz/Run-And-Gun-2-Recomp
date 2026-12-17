#include <stdio.h>
#include <stdlib.h>
#include <SDL3/SDL.h>
extern SDL_Texture *crt_texture(SDL_Renderer*,unsigned,unsigned,const void*,int,int,int,SDL_PixelFormat,int,int);
extern void crt_shutdown(void);
int main(int argc,char **argv){
 if(!SDL_Init(SDL_INIT_VIDEO))return 1;
 SDL_Window *w=SDL_CreateWindow("CRT check",640,480,SDL_WINDOW_HIDDEN);
 SDL_Renderer *r=SDL_CreateRenderer(w,"vulkan");
 if(!r){fprintf(stderr,"%s\n",SDL_GetError());return 2;}
 static unsigned src[1536*672];
 for(int i=0;i<1536*672;i++)src[i]=(i%47)*0x50403;
 int errors=0;
 for(int id=1;id<=16;id++){
  if(id==8||(argc>1&&id!=atoi(argv[1])))continue;
  for(int n=0;n<3;n++){
   int scale=id==14?3:1,width=(n==2?512:384)*scale;
   int ow=n==2?3840:n==1?1920:640,oh=n==2?2160:n==1?1440:480;
   SDL_Texture *out=crt_texture(r,id,70,src,width,224*scale,1536*4,SDL_PIXELFORMAT_XRGB8888,ow,oh);
   if(!out||out->w!=ow||out->h!=oh){errors++;break;}
   SDL_Texture *target=SDL_CreateTexture(r,SDL_PIXELFORMAT_BGRA32,SDL_TEXTUREACCESS_TARGET,ow,oh);
   if(!target||!SDL_SetRenderTarget(r,target)||!SDL_RenderTexture(r,out,NULL,NULL))return 3;
   SDL_Surface *pixels=SDL_RenderReadPixels(r,NULL);
   if(!pixels||pixels->w!=ow||pixels->h!=oh||SDL_BYTESPERPIXEL(pixels->format)!=4)return 4;
   unsigned hash=1,lit=0;
   for(int y=0;y<oh;y++){
    Uint32 *row=(Uint32 *)((Uint8 *)pixels->pixels+y*pixels->pitch);
    for(int x=0;x<ow;x++){hash=hash*31+row[x];lit+=(row[x]&0xffffff)!=0;}
   }
   SDL_DestroySurface(pixels);SDL_SetRenderTarget(r,NULL);SDL_RenderPresent(r);SDL_DestroyTexture(target);
   if(!lit)errors++;
   printf("CRT %d %dx%d hash %08x lit %u\n",id,ow,oh,hash,lit);fflush(stdout);
  }
 }
 crt_shutdown();SDL_DestroyRenderer(r);SDL_DestroyWindow(w);SDL_Quit();return errors;
}
