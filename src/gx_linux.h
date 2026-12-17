/* Native SDL3 presentation for the GX software renderer. */
#include <time.h>
#include <sys/stat.h>
#include "gx_hd.h"
#include "../v104/audio_live_v071.h"
#include "linux_sdl.h"
static GXRenderer renderer;
static GXHDRenderer hd;
static GXAspect aspect;
static int64_t deadline;
static const char save_path[]="native_saves/eeprom.bin";

static int gx_desktop_open(GXBoard *b,const char *graphics){
 if(!gx_renderer_init(&renderer,graphics)){
  fputs("Missing GX graphics\n",stderr);return 0;
 }
 if(!lopen("Run and Gun 2 Recomp","linux-settings.txt"))return 0;
 mkdir("native_saves",0700);
 FILE *f=fopen(save_path,"rb");
 if(f){
  uint8_t data[128];
  if(fread(data,1,128,f)==128 && fgetc(f)==EOF){
   for(int i=0;i<64;i++)b->eeprom.words[i]=gx_be16(data+i*2);
  }else{fclose(f);fputs("Invalid EEPROM file\n",stderr);return 0;}
  fclose(f);
 }
 setenv("RUNGUN_AUDIO_LIVE","1",0);
 rg_audio_live_init();
 return 1;
}

static int gx_desktop_poll(GXBoard *b){
 unsigned bits=lpoll();
 b->inputs=~((bits&255u)<<24);
 b->dsw=(b->dsw|0x100u)&~(bits&0x100u);
 b->service=(bits&512)?0xf7ffffffu:0xffffffffu;
 return !lquit;
}
static void gx_desktop_draw(const GXBoard *b,const uint8_t *m){
 unsigned w=gx_present_width(&aspect,m,lwide);
 gx_renderer_frame(&renderer,b,m,w);
 if(!boot_ready){
  unsigned lit=0;
  for(unsigned i=0;i<w*224&&lit<=256;i++)lit+=renderer.image[i]!=0;
  boot_stable=lit>256?boot_stable+1:0;
  if(boot_stable<6&&b->video.frames<1200){lpresent();return;}
  boot_ready=1;
  fprintf(stderr,"GX_BOOT reveal frame=%llu stable=%u\n",(unsigned long long)b->video.frames,boot_stable);
 }
 unsigned scale=rg_mp_source_scale(crt_ids[lfilter],lscale);
 if(scale>1)gx_hd_frame(&hd,&renderer,b,m,w,scale);
 ldraw(scale>1?hd.image:renderer.image,w*scale,224*scale,w*scale*4,SDL_PIXELFORMAT_XRGB8888);
}
static int64_t now_ns(void){
 struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);
 return (int64_t)t.tv_sec*1000000000+t.tv_nsec;
}
static void gx_copy_display_state(uint8_t *destination,const uint8_t *m){
 static const unsigned ranges[][2]={{0xd20000,0x4000},{0xd40000,0x18004},{0xd80000,0x20},{0xe00000,0x20},{0xe40000,4},{0xe60000,0x1000},{0xe80000,0x10000},{0xf00000,0x8000}};
 for(unsigned i=0;i<sizeof ranges/sizeof ranges[0];i++)memcpy(destination+ranges[i][0],m+ranges[i][0],ranges[i][1]);
}
static uint8_t gx_pending_display[0x1000000];
static GXBoard gx_pending_board;
static unsigned gx_pending_valid;
static void gx_desktop_frame(GXBoard *b){
 const uint8_t *m=gx_main_memory();
 if(!(m[0xe40000]&1)){
  if(gx_court_bank_delay(m)){
   if(gx_pending_valid){
    unsigned before=gx_pending_display[0xd4a018]&15;
    gx_court_complete_bank(gx_pending_display,m);
    unsigned after=gx_pending_display[0xd4a018]&15;
    if(before!=after)printf("GX_SPRITE_BANK_SYNC frame=%llu old=%u new=%u\n",
       (unsigned long long)gx_pending_board.video.frames,before,after);
    gx_desktop_draw(&gx_pending_board,gx_pending_display);
   }
   gx_copy_display_state(gx_pending_display,m);
   gx_pending_board.tiles=b->tiles;
   gx_pending_board.video=b->video;
   gx_pending_board.ticks=b->ticks;
   gx_pending_valid=1;
  }else{
   gx_pending_valid=0;
   gx_desktop_draw(b,m);
  }
 }
 int64_t now=now_ns();
 if(deadline<now-100000000)deadline=now;
 deadline+=16896000;
 if(deadline>now){
  struct timespec t={deadline/1000000000,deadline%1000000000};
  clock_nanosleep(CLOCK_MONOTONIC,TIMER_ABSTIME,&t,NULL);
 }
 rg_audio_host_pump();
}
static void gx_desktop_audio(const float speaker[2]){
 int16_t out[2];
 for(int i=0;i<2;i++){
  float v=speaker[i]*32768;
  out[i]=v>32767?32767:v< -32768?-32768:(int16_t)v;
 }
 rg_audio_live_sample(out);
}
static void gx_desktop_close(GXBoard *b){
 const char *tmp="native_saves/eeprom.tmp";
 FILE *f=fopen(tmp,"wb");
 if(f){
  for(int i=0;i<64;i++){fputc(b->eeprom.words[i]>>8,f);fputc(b->eeprom.words[i]&255,f);}
  int failed=ferror(f);
  if(fclose(f)||failed||rename(tmp,save_path))perror(save_path);
 }else perror(tmp);
 rg_audio_live_close();
 free(renderer.ttl);free(renderer.terrain);free(renderer.sprites);
}
