/* SDL 3.2 Linux desktop. Both boards use the same eight active-high input bits. */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <dlfcn.h>
#include <SDL3/SDL.h>
#include "../gpu_v104/multipass_policy_v087.h"
static void *crt_module;
static void (*crt_shutdown)(void);
static SDL_Texture *(*crt_apply)(SDL_Renderer *,unsigned,unsigned,const void *,int,int,int,SDL_PixelFormat,int,int);
static const char *filters[]={"Pixel","Lisse","Scanlines","Easy doux","Lottes RGB","EasyMode",
 "Lottes Mask","Lottes Courbe","CRT Aperture","CRT Pi","Composite","S-Video","Scanlines CRT",
 "Geom Deluxe","Guest Advanced","Guest HD","Guest NTSC","Royale"};
static const int crt_ids[]={0,0,0,1,2,3,4,5,6,7,9,10,11,12,13,14,15,16};
static int lcount=3;
static unsigned lstrength=70;
static int lratio;
static SDL_PixelFormat lformat;
static void load_crt(SDL_Renderer *renderer){
 if(strcmp(SDL_GetRendererName(renderer),"vulkan"))return;
 char path[4096];snprintf(path,sizeof path,"%scrt/linux-crt.so",SDL_GetBasePath());
 crt_module=dlopen(path,RTLD_NOW|RTLD_LOCAL);
 if(!crt_module){fprintf(stderr,"CRT unavailable: %s\n",dlerror());return;}
 *(void **)(&crt_apply)=dlsym(crt_module,"crt_texture");
 *(void **)(&crt_shutdown)=dlsym(crt_module,"crt_shutdown");
 if(crt_apply&&crt_shutdown)lcount=sizeof(crt_ids)/sizeof(crt_ids[0]);
 else crt_apply=NULL;
}
extern void rg_audio_host_volume(unsigned);
static SDL_Window *lw;
static SDL_Renderer *lr;
static SDL_Texture *lt,*filtered,*font;
static unsigned lscale=1, lvolume=100, lwide=1, lfilter, lfullscreen;
static unsigned lcap;
static const char *profiles[]={"16:9 Original style","16:9 HD","4:3 Original style","4:3 HD","Personnalisé"};
static int profile(void){
 if(!lfullscreen||lcap)return 4;
 int base=lwide?0:2;
 if(crt_ids[lfilter]==3&&lscale==1&&lstrength==70)return base;
 if(crt_ids[lfilter]==14&&lscale==3)return base+1;
 return 4;
}
static void apply_profile(int p){
 if(lcount<=3)return;
 lwide=p<2;lscale=p&1?3:1;lstrength=p&1?100:70;lcap=0;
 for(int i=3;i<lcount;i++)if(crt_ids[i]==(p&1?14:3))lfilter=i;
 if(!lfullscreen&&SDL_SetWindowFullscreen(lw,true))lfullscreen=1;
}
static SDL_Rect viewport(int w,int h,int wide){
 int a=wide?16:4,b=wide?9:3;
 int x=w,y=(int)((int64_t)w*b/a);
 if(y>h){y=h;x=(int)((int64_t)h*a/b);}
 return (SDL_Rect){(w-x)/2,(h-y)/2,x,y};
}

static SDL_Gamepad *lp;

static int lwidth,lheight,lrow,lpaused,lquit,lservice,lcapture,lauto;
static const char *lconfig;
/* SDL Gamepad handles native Valve HID devices and Steam Input virtual pads.
   Keep the physical controller preferred when it wakes after another pad. */
static unsigned stick_state,pad_epoch;
static Uint64 reconnect_at;
static int steam_pad(SDL_JoystickID id){
 const char *name=SDL_GetGamepadNameForID(id);
 return SDL_GetGamepadVendorForID(id)==0x28de ||
        (name&&SDL_strcasestr(name,"Steam Controller"));
}
static void lconnect(void){
 if(lp&&!SDL_GamepadConnected(lp)){
  SDL_CloseGamepad(lp);lp=NULL;pad_epoch++;stick_state=0;
  fputs("Linux gamepad disconnected\n",stderr);
 }
 reconnect_at=SDL_GetTicks()+1000;
 if(lp&&steam_pad(SDL_GetGamepadID(lp)))return;
 int count=0;SDL_JoystickID *ids=SDL_GetGamepads(&count);
 for(int preferred=1;preferred>=0;preferred--){
  if(!preferred&&lp)break;
  for(int i=0;i<count;i++){
   if(steam_pad(ids[i])!=preferred)continue;
   SDL_Gamepad *p=SDL_OpenGamepad(ids[i]);
   if(!p)continue;
   if(lp)SDL_CloseGamepad(lp);
   lp=p;pad_epoch++;stick_state=0;
   fprintf(stderr,"Linux gamepad: %s %04x:%04x touchpads=%d SteamInput=%d\n",
     SDL_GetGamepadName(lp),SDL_GetGamepadVendor(lp),SDL_GetGamepadProduct(lp),
     SDL_GetNumGamepadTouchpads(lp),!!SDL_GetGamepadSteamHandle(lp));
   break;
  }
 }
 SDL_free(ids);
}
static unsigned directions(int x,int y,unsigned held){
 /* Radial dead zone and eight sectors. Use a smaller threshold on release. */
 int ax=SDL_abs(x),ay=SDL_abs(y),limit=held?7500:10500;
 if((int64_t)x*x+(int64_t)y*y<(int64_t)limit*limit)return 0;
 unsigned d=0;
 if(ax*100>=ay*41)d|=x<0?1:2;
 if(ay*100>=ax*41)d|=y<0?4:8;
 return d;
}
static const SDL_GamepadButton arcade_buttons[]={
 SDL_GAMEPAD_BUTTON_DPAD_LEFT,SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
 SDL_GAMEPAD_BUTTON_DPAD_UP,SDL_GAMEPAD_BUTTON_DPAD_DOWN,
 SDL_GAMEPAD_BUTTON_SOUTH,SDL_GAMEPAD_BUTTON_EAST,SDL_GAMEPAD_BUTTON_WEST,
 SDL_GAMEPAD_BUTTON_START,SDL_GAMEPAD_BUTTON_BACK};
static unsigned lpad(void){
 if(!lp)return 0;
 unsigned bits=0;
 for(unsigned i=0;i<SDL_arraysize(arcade_buttons);i++)
  if(SDL_GetGamepadButton(lp,arcade_buttons[i]))bits|=1u<<i;
 int x=SDL_GetGamepadAxis(lp,SDL_GAMEPAD_AXIS_LEFTX);
 int y=SDL_GetGamepadAxis(lp,SDL_GAMEPAD_AXIS_LEFTY);
 stick_state=directions(x,y,stick_state);
 if(bits&15)return bits;
 if(stick_state)return bits|stick_state;
 if(SDL_GetNumGamepadTouchpads(lp)>=2&&steam_pad(SDL_GetGamepadID(lp))){
  bool down=false;float tx=0,ty=0;
  if(SDL_GetGamepadTouchpadFinger(lp,0,0,&down,&tx,&ty,NULL)&&down)
   bits|=directions((int)((tx-.5f)*65534),(int)((ty-.5f)*65534),0);
 }
 return bits;
}
/* Defer a single Start/Select briefly so the menu chord doesn't insert a
   credit or launch a game. Short taps still span several arcade frames. */
typedef struct {unsigned pending,active;Uint64 since,until;} ArcadePair;
static unsigned arcade_pair(ArcadePair *s,unsigned pad,Uint64 now){
 unsigned key=pad&384;
 if(key==384){*s=(ArcadePair){0};return 0;}
 if(s->pending&&(!key||key!=s->pending||now-s->since>=95)){
  s->active=s->pending;s->until=now+55;s->pending=0;
 }
 if(s->active&&now>=s->until&&key!=s->active)s->active=0;
 if(key&&!s->pending&&key!=s->active){s->pending=key;s->since=now;}
 return s->active;
}
static void set_pause(int open){
 lpaused=open;
 if(open)SDL_ShowCursor();else SDL_HideCursor();
}
static void lclose(void){
 if(lw)SDL_ShowCursor();
 if(lp)SDL_CloseGamepad(lp);
 if(crt_shutdown)crt_shutdown();
 if(crt_module)dlclose(crt_module);
 SDL_DestroyTexture(font);SDL_DestroyTexture(lt);SDL_DestroyRenderer(lr);SDL_DestroyWindow(lw);
 SDL_Quit();
}
static int lopen(const char *title,const char *settings){
 lconfig=settings;
 int configured=0;
 FILE *f=fopen(settings,"r");
 if(f){
  unsigned s,v,w,t,b;
  if(fscanf(f,"%u%u%u%u%u",&s,&v,&w,&t,&b)==5&&s>=1&&s<=3&&v<=100&&w<=1&&t<sizeof(crt_ids)/sizeof(crt_ids[0])&&b<=1){
   configured=1;lscale=s;lvolume=v;lwide=w;lfilter=t;lfullscreen=b;
   unsigned strength;if(fscanf(f,"%u",&strength)==1&&strength<=100)lstrength=strength;
   unsigned cap;if(fscanf(f,"%u",&cap)==1&&cap<=2)lcap=cap;
  }
  fclose(f);
 }
 SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_HIDAPI_STEAM,"1",SDL_HINT_DEFAULT);
 if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD))goto fail;
 lw=SDL_CreateWindow(title,1024,576,SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY);
 if(!lw)goto fail;
 set_pause(0);
 SDL_SetWindowMinimumSize(lw,480,300);
 if(lfullscreen)SDL_SetWindowFullscreen(lw,true);
 lr=SDL_CreateRenderer(lw,getenv("RG_RENDERER"));
 if(!lr)lr=SDL_CreateRenderer(lw,NULL);
 if(!lr)goto fail;
 fprintf(stderr,"Linux display: %s / %s\n",SDL_GetCurrentVideoDriver(),SDL_GetRendererName(lr));
 load_crt(lr);if((int)lfilter>=lcount)lfilter=0;
 if(!configured&&lcount>3)apply_profile(0);
 rg_audio_host_volume(lvolume);lconnect();atexit(lclose);
 return 1;
fail:
 fprintf(stderr,"SDL: %s\n",SDL_GetError());lclose();return 0;
}
static void lsave(void){
 char tmp[256];snprintf(tmp,sizeof tmp,"%s.tmp",lconfig);
 FILE *f=fopen(tmp,"w");
 if(!f){perror(tmp);return;}
 int n=fprintf(f,"%u %u %u %u %u %u %u\n",lscale,lvolume,lwide,lfilter,lfullscreen,lstrength,lcap);
 if(fclose(f)||n<0||rename(tmp,lconfig))perror(lconfig);
}
#include "linux_menu.h"
static void lpresent(void){
 int w,h;if(!SDL_GetRenderOutputSize(lr,&w,&h)||w<1||h<1)return;
 SDL_SetRenderScale(lr,1,1);
 SDL_SetRenderDrawColor(lr,0,0,0,255);SDL_RenderClear(lr);
 SDL_Texture *tex=filtered?filtered:lt;
 if(tex){
  SDL_Rect v=viewport(w,h,lratio);
  SDL_FRect dst={v.x,v.y,v.w,v.h};
  SDL_SetTextureScaleMode(tex,(filtered?(v.w!=tex->w||v.h!=tex->h):lfilter==1)?SDL_SCALEMODE_LINEAR:SDL_SCALEMODE_NEAREST);
  SDL_RenderTexture(lr,tex,NULL,&dst);
  if(!filtered&&lfilter==2){
   SDL_SetRenderDrawBlendMode(lr,SDL_BLENDMODE_BLEND);
   SDL_SetRenderDrawColor(lr,0,0,0,82);
   for(int i=0;i<224;i++){
    SDL_FRect line={dst.x,dst.y+i*dst.h/224,dst.w,dst.h/560};
    SDL_RenderFillRect(lr,&line);
   }
  }
 }
 if(lpaused)draw_menu(w,h);
 else if(startup_visible())draw_startup(w,h);
 SDL_RenderPresent(lr);
}
static void ldraw(const void *src,int w,int h,int pitch,SDL_PixelFormat format){
 lratio=w*224>400*h;filtered=NULL;
 if(lfilter>=3&&crt_apply){
  int dw=0,dh=0;SDL_GetRenderOutputSize(lr,&dw,&dh);
  SDL_Rect v=viewport(dw,dh,lratio);
  unsigned ow=v.w,oh=v.h;
  if(crt_ids[lfilter]>=12)rg_mp_output_size(lcap,&ow,&oh);
  if(ow>=64&&oh>=64){
   static int last[7];
   int state[]={crt_ids[lfilter],w,h,v.w,v.h,(int)ow,(int)oh};
   if(memcmp(last,state,sizeof state)){
    memcpy(last,state,sizeof state);
    fprintf(stderr,"CRT mode=%d source=%dx%d viewport=%dx%d output=%ux%u\n",state[0],w,h,v.w,v.h,ow,oh);
   }
   filtered=crt_apply(lr,crt_ids[lfilter],lstrength,src,w,h,pitch,format,ow,oh);
   if(filtered){lpresent();return;}
   fprintf(stderr,"CRT failed: %s, reverting to Pixel\n",filters[lfilter]);lfilter=0;lsave();
  }
 }
 if(!lt||w!=lwidth||h!=lheight||format!=lformat){
  lformat=format;
  SDL_DestroyTexture(lt);lt=SDL_CreateTexture(lr,format,SDL_TEXTUREACCESS_STREAMING,w,h);
  lwidth=w;lheight=h;
 }
 if(!lt||!SDL_UpdateTexture(lt,NULL,src,pitch)){
  fprintf(stderr,"Texture: %s\n",SDL_GetError());lquit=1;return;
 }
 lpresent();
}
static void ladjust(int row,int dir){
 switch(row){
 case 0:set_pause(0);return;
 case 1:{
  int p=profile();apply_profile(p==4?(dir<0?3:0):(p+dir+4)%4);break;
 }
 case 2:if(SDL_SetWindowFullscreen(lw,!lfullscreen))lfullscreen=!lfullscreen;break;
 case 3:lwide=!lwide;break;
 case 4:lscale=((int)lscale+dir+2)%3+1;break;
 case 5:lfilter=((int)lfilter+dir+lcount)%lcount;break;
 case 6:if(crt_ids[lfilter]>=12)return;
  lstrength=SDL_clamp((int)lstrength+dir*10,0,100);break;
 case 7:if(crt_ids[lfilter]<12)return;
  lcap=((int)lcap+3+dir)%3;break;
 case 8:lvolume=SDL_clamp((int)lvolume+dir*10,0,100);rg_audio_host_volume(lvolume);break;
 case 9:lquit=1;return;
 }
 lsave();
}
static int menu_chord(unsigned pad,unsigned previous){
 const unsigned both=(1u<<7)|(1u<<8);
 return (pad&both)==both&&(previous&both)!=both;
}
static unsigned lpoll(void){
 static unsigned prev,epoch;
 static ArcadePair pair;
 static Uint64 action_until[3];
 static int block;
 unsigned bits=0;
 do{
  SDL_Event e;int toggle=0,move=0,dir=0,ok=0;
  unsigned taps=0;
  if((!lp&&SDL_GetTicks()>=reconnect_at)||(lp&&!SDL_GamepadConnected(lp)))lconnect();
  while(SDL_PollEvent(&e)){
   if(e.type==SDL_EVENT_WINDOW_FOCUS_GAINED||e.type==SDL_EVENT_WINDOW_MOUSE_ENTER||
      e.type==SDL_EVENT_WINDOW_ENTER_FULLSCREEN||e.type==SDL_EVENT_WINDOW_LEAVE_FULLSCREEN)
    set_pause(lpaused);
   if(e.type==SDL_EVENT_QUIT||e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED)lquit=1;
   if(e.type==SDL_EVENT_GAMEPAD_ADDED||e.type==SDL_EVENT_GAMEPAD_REMOVED||e.type==SDL_EVENT_GAMEPAD_REMAPPED)lconnect();
   if(e.type==SDL_EVENT_GAMEPAD_BUTTON_DOWN&&lp&&e.gbutton.which==SDL_GetGamepadID(lp)){
    for(unsigned i=0;i<SDL_arraysize(arcade_buttons);i++)
     if(e.gbutton.button==arcade_buttons[i])taps|=1u<<i;
   }
   if(lpaused&&(e.type==SDL_EVENT_MOUSE_MOTION||e.type==SDL_EVENT_MOUSE_BUTTON_DOWN)){
    SDL_ConvertEventToRenderCoordinates(lr,&e);
    int click=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN;
    float x=(click?e.button.x:e.motion.x)-menu_x,y=(click?e.button.y:e.motion.y)-menu_y;
    if(x>=10&&x<378&&y>=48&&y<348){
     lrow=(int)((y-48)/30);
     if(click&&e.button.button==SDL_BUTTON_LEFT){
      if(lrow==0||lrow==9)ok=1;else dir=x<194?-1:1;
     }
    }
   }
   if(e.type!=SDL_EVENT_KEY_DOWN||e.key.repeat)continue;
   switch(e.key.scancode){
   case SDL_SCANCODE_ESCAPE:toggle=1;break;
   case SDL_SCANCODE_F11:ladjust(2,1);break;
   case SDL_SCANCODE_F4:ladjust(3,1);break;
   case SDL_SCANCODE_F5:lauto=1;lwide=1;lsave();break;
   case SDL_SCANCODE_F2:lservice=1;break;
   case SDL_SCANCODE_F6:lcapture=1;break;
   case SDL_SCANCODE_UP:move=-1;break;
   case SDL_SCANCODE_DOWN:move=1;break;
   case SDL_SCANCODE_LEFT:dir=-1;break;
   case SDL_SCANCODE_RIGHT:dir=1;break;
   case SDL_SCANCODE_RETURN:ok=1;break;
   default:break;
   }
  }
  const bool *k=SDL_GetKeyboardState(NULL);
  int focus=(SDL_GetWindowFlags(lw)&SDL_WINDOW_INPUT_FOCUS)!=0;
  Uint64 now=SDL_GetTicks();
  if(epoch!=pad_epoch||!focus){
   epoch=pad_epoch;prev=0;pair=(ArcadePair){0};stick_state=0;
   memset(action_until,0,sizeof action_until);
  }
  unsigned pad=focus?(lpad()|taps):0,pressed=pad&~prev;
  if(menu_chord(pad,prev))toggle=1;
  prev=pad;
  if(toggle){set_pause(!lpaused);lrow=0;block=1;}
  else if(lpaused){
   if(pressed&4)move=-1;
   if(pressed&8)move=1;
   if(pressed&1)dir=-1;
   if(pressed&2)dir=1;
   lrow=(lrow+move+10)%10;
   if(ok||(pressed&16))ladjust(lrow,1);
   else if(dir&&lrow>0&&lrow<9)ladjust(lrow,dir);
  }
  if(lpaused&&!lquit){lpresent();SDL_Delay(16);}
  bits=pad;
  if(lpaused||block||lquit){
   pair=(ArcadePair){0};memset(action_until,0,sizeof action_until);
  }else if(focus){
   bits=(bits&~384u)|arcade_pair(&pair,pad,now);
   for(unsigned i=0;i<3;i++){
    unsigned mask=16u<<i;
    if(pressed&mask)action_until[i]=now+35;
    if(now<action_until[i])bits|=mask;
   }
  }
  if(focus){
   SDL_Scancode codes[]={SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT,SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,
    SDL_GetScancodeFromKey(SDLK_Z,NULL),SDL_GetScancodeFromKey(SDLK_X,NULL),SDL_GetScancodeFromKey(SDLK_C,NULL),
    SDL_SCANCODE_RETURN,SDL_SCANCODE_5,SDL_SCANCODE_F8};
   for(unsigned i=0;i<10;i++)if(k[codes[i]])bits|=1u<<i;
   if(k[SDL_SCANCODE_1])bits|=128;
  }
  if(block){if(!(bits&~15u))block=0;bits=0;}
 }while(lpaused&&!lquit);
 return bits;
}
