/* Standalone input monitor. Use the same SDL selection and bindings as the games. */
#include "linux_sdl.h"
void rg_audio_host_volume(unsigned value){(void)value;}
int main(int argc,char **argv){
 int timed=argc>1&&strcmp(argv[1],"--timed")==0;
 SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_HIDAPI_STEAM,"1",SDL_HINT_DEFAULT);
 if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD))return 1;
 lw=SDL_CreateWindow("Run and Gun  /  Test manette",640,448,SDL_WINDOW_HIGH_PIXEL_DENSITY);
 if(!lw)return 2;
 lr=SDL_CreateRenderer(lw,NULL);if(!lr)return 3;
 atexit(lclose);font_open();lconnect();
 unsigned prev=0,seen=0,epoch=0;ArcadePair pair={0};
 Uint64 start=SDL_GetTicks();int released=1;
 const char *names[]={"Gauche","Droite","Haut","Bas","A","B","X","START","SELECT","Pause"};
 while(!lquit){
  SDL_Event e;
  while(SDL_PollEvent(&e)){
   if(e.type==SDL_EVENT_QUIT||e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED||
      (e.type==SDL_EVENT_KEY_DOWN&&e.key.scancode==SDL_SCANCODE_ESCAPE))lquit=1;
   if(e.type==SDL_EVENT_GAMEPAD_ADDED||e.type==SDL_EVENT_GAMEPAD_REMOVED)lconnect();
  }
  Uint64 now=SDL_GetTicks();
  if(!lp&&now>=reconnect_at)lconnect();
  if(epoch!=pad_epoch){epoch=pad_epoch;prev=seen=0;pair=(ArcadePair){0};released=1;}
  unsigned pad=lpad();
  if(menu_chord(pad,prev)){released=0;pair=(ArcadePair){0};}
  if(!(pad&384))released=1;
  unsigned bits=(pad&127)|(released?arcade_pair(&pair,pad,now):((pad&384)==384?512:0));
  prev=pad;seen|=bits;
  int w,h;SDL_GetRenderOutputSize(lr,&w,&h);
  SDL_SetRenderScale(lr,w/640.f,h/448.f);
  SDL_SetRenderDrawColor(lr,11,22,38,255);SDL_RenderClear(lr);
  label(25,28,"RUN AND GUN   /   TEST MANETTE",0xffa042,0);
  label(25,57,lp?SDL_GetGamepadName(lp):"En attente de la manette...",0x91cfff,0);
  for(unsigned i=0;i<10;i++){
   float x=24+(i%2)*304,y=84+(i/2)*49;
   int active=(bits>>i)&1,done=(seen>>i)&1;
   panel_rect(x,y,286,40,active?0x6feb90:0x192c43,255);
   label(x+12,y+20,names[i],active?0x101724:0xffffff,0);
   label(x+272,y+20,active?"Actif":done?"OK":"-",active?0x101724:done?0x6feb90:0x91cfff,1);
  }
  label(25,351,"Déplacement : croix, stick ou pavé gauche",0xdce5f6,0);
  label(25,378,"Pause : START + SELECT     |     Y : sans action",0xdce5f6,0);
  if(timed){
   char msg[72];snprintf(msg,sizeof msg,"Échap pour quitter     |     %d s restantes",45-(int)((now-start)/1000));
   label(25,416,msg,0xffad59,0);
   if(now-start>=45000)lquit=1;
  }else label(25,416,"Échap pour quitter",0xffad59,0);
  SDL_RenderPresent(lr);SDL_Delay(8);
 }
 printf("Detected controls: %03x / 3ff\n",seen);
 return 0;
}
