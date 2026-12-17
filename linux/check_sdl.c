#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
#include "linux_sdl.h"
static unsigned volume;
void rg_audio_host_volume(unsigned value){volume=value;}
int main(void){
 SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
 assert(lopen("Test SDL","test-settings.txt"));
 ArcadePair pair={0};
 assert(!arcade_pair(&pair,256,1)&&!arcade_pair(&pair,384,50));
 assert(!arcade_pair(&pair,128,100)&&arcade_pair(&pair,0,110)==128);
 assert(arcade_pair(&pair,0,150)==128&&!arcade_pair(&pair,0,180));
 assert(!directions(3000,4000,0)&&directions(12000,-12000,0)==6);
 assert(directions(-32000,9000,0)==1&&directions(0,8000,8)==8);
 SDL_VirtualJoystickDesc d;
 SDL_INIT_INTERFACE(&d);
 d.type=SDL_JOYSTICK_TYPE_GAMEPAD;
 d.naxes=SDL_GAMEPAD_AXIS_COUNT;d.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;
 SDL_JoystickID fallback=SDL_AttachVirtualJoystick(&d);
 assert(fallback);lpoll();assert(lp);
 SDL_VirtualJoystickTouchpadDesc touch[2]={{.nfingers=1},{.nfingers=1}};
 d.name="Steam Controller test";d.ntouchpads=2;d.touchpads=touch;
 SDL_JoystickID id=SDL_AttachVirtualJoystick(&d);
 assert(id);
 lpoll();assert(lp&&SDL_GetGamepadID(lp)==id);
 SDL_Joystick *js=SDL_GetGamepadJoystick(lp);
 assert(SDL_SetJoystickVirtualTouchpad(js,0,0,true,.05f,.95f,1));
 SDL_UpdateGamepads();assert(lpad()==9);
 assert(SDL_SetJoystickVirtualButton(js,SDL_GAMEPAD_BUTTON_DPAD_RIGHT,true));
 SDL_UpdateGamepads();assert(lpad()==2);
 assert(SDL_SetJoystickVirtualButton(js,SDL_GAMEPAD_BUTTON_DPAD_RIGHT,false));
 assert(SDL_SetJoystickVirtualTouchpad(js,0,0,false,.05f,.95f,0));
 for(unsigned i=4;i<=6;i++){
  assert(SDL_SetJoystickVirtualButton(js,arcade_buttons[i],true));
  SDL_UpdateGamepads();assert(lpad()==(1u<<i));
  assert(SDL_SetJoystickVirtualButton(js,arcade_buttons[i],false));SDL_UpdateGamepads();
 }
 assert(SDL_SetJoystickVirtualButton(js,SDL_GAMEPAD_BUTTON_NORTH,true));
 SDL_UpdateGamepads();assert(lpad()==0);
 SDL_Event unused={0};unused.type=SDL_EVENT_KEY_DOWN;unused.key.scancode=SDL_SCANCODE_P;
 assert(SDL_PushEvent(&unused));lpoll();assert(!lpaused&&!SDL_CursorVisible());
 assert(SDL_SetJoystickVirtualButton(js,SDL_GAMEPAD_BUTTON_START,true));
 SDL_UpdateGamepads();unsigned start=lpad();assert(start==128&&!menu_chord(start,0));
 assert(SDL_SetJoystickVirtualButton(js,SDL_GAMEPAD_BUTTON_BACK,true));
 SDL_UpdateGamepads();unsigned both=lpad();
 assert(menu_chord(both,start)&&menu_chord(both,256)&&!menu_chord(both,both));
 assert(SDL_SetJoystickVirtualButton(js,SDL_GAMEPAD_BUTTON_BACK,false));
 assert(SDL_SetJoystickVirtualButton(js,SDL_GAMEPAD_BUTTON_SOUTH,true));
 assert(SDL_SetJoystickVirtualButton(js,SDL_GAMEPAD_BUTTON_START,true));
 assert(SDL_SetJoystickVirtualAxis(js,SDL_GAMEPAD_AXIS_LEFTX,-18000));
 SDL_UpdateGamepads();assert((lpad()&145)==145);
 assert(SDL_DetachVirtualJoystick(id));lpoll();assert(lp&&SDL_GetGamepadID(lp)==fallback);
 id=SDL_AttachVirtualJoystick(&d);lpoll();assert(lp&&SDL_GetGamepadID(lp)==id);
 assert(SDL_DetachVirtualJoystick(id));assert(SDL_DetachVirtualJoystick(fallback));lpoll();
 SDL_Rect wide=viewport(2560,1440,1),classic=viewport(2560,1440,0);
 assert(wide.w==2560&&wide.h==1440&&wide.x==0);
 assert(classic.w==1920&&classic.h==1440&&classic.x==320);
 assert(rg_mp_source_scale(13,3)==1&&rg_mp_source_scale(14,3)==3);
 lcount=18;lfullscreen=1;lscale=1;lfilter=0;
 for(int i=0;i<4;i++){
  ladjust(1,1);assert(profile()==i);
  assert(lwide==(i<2)&&lscale==((i&1)?3u:1u));
  assert(crt_ids[lfilter]==((i&1)?14:3)&&lstrength==((i&1)?100u:70u));
 }
 ladjust(7,1);assert(lcap==1&&profile()==4);
 ladjust(1,-1);assert(lcap==0&&profile()==3);
 lscale=1;lfilter=0;
 unsigned pixels[512*224]={0};
 assert(!SDL_CursorVisible());
 set_pause(1);assert(SDL_CursorVisible());
 ladjust(0,1);assert(!lpaused&&!SDL_CursorVisible());
 set_pause(1);assert(SDL_CursorVisible());
 for(int i=0;i<3;i++){
  ldraw(pixels,512,224,512*4,SDL_PIXELFORMAT_XRGB8888);
  if(i==2)lfilter=0;else ladjust(5,1);ladjust(4,1);
 }
 assert(!lquit&&lscale==1&&lfilter==0);
 ladjust(8,-1);assert(volume==90);
 SDL_Event e={0};e.type=SDL_EVENT_KEY_DOWN;e.key.scancode=SDL_SCANCODE_ESCAPE;
 assert(SDL_PushEvent(&e));lpoll();assert(!lpaused&&!SDL_CursorVisible());
 puts("SDL desktop OK");
}
