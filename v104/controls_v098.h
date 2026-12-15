#ifndef RG_CONTROLS_V098_H
#define RG_CONTROLS_V098_H
/* Stable SDL2 controller button numbering; Win32 adapter is isolated below. */
#define RG_CONTROL_COUNT 9u
#define RG_PAD_BUTTON_COUNT 15u
static const unsigned rg_default_keys[9]={0x25,0x27,0x26,0x28,'Z','X','C',0x0d,'5'};
static const unsigned rg_default_pad[9]={13,14,11,12,0,1,2,6,4};
static inline unsigned rg_bind_mask(unsigned button){return button<RG_PAD_BUTTON_COUNT?1u<<button:0;}
static inline unsigned rg_bound_game(unsigned buttons,const unsigned *map){unsigned out=0;for(unsigned i=0;i<8;i++)if(buttons&rg_bind_mask(map[i]))out|=1u<<i;return out;}
#ifdef _WIN32
#include <wchar.h>
/* SDL is loaded from the packaged engine directory, never from arbitrary PATH. */
typedef struct {unsigned key[9],pad[9],device,audio,capture,capture_pad,armed,revision;} RGControls;
static RGControls rg_controls;
static HMODULE rg_sdl;
static void *rg_sdl_pad;
static int rg_sdl_index=-1,rg_sdl_count;
static uint64_t rg_sdl_next;
static char rg_sdl_names[16][128];
static int rg_sdl_indices[16];
static int (*rg_sdl_init_sub)(uint32_t);
static void (*rg_sdl_quit_sub)(uint32_t);
static int (*rg_sdl_num)(void);
static int (*rg_sdl_is)(int);
static const char *(*rg_sdl_name)(int);
static void *(*rg_sdl_open)(int);
static void (*rg_sdl_release)(void *);
static int (*rg_sdl_attached)(void *);
static void (*rg_sdl_update)(void);
static uint8_t (*rg_sdl_button)(void *,int);
static int16_t (*rg_sdl_axis)(void *,int);
static int (*rg_sdl_events)(int);
static void rg_controls_log(void){fprintf(stderr,"LIVE_CONTROLS %u %u",rg_controls.device,rg_controls.audio);for(unsigned i=0;i<9;i++)fprintf(stderr," %u",rg_controls.key[i]);for(unsigned i=0;i<9;i++)fprintf(stderr," %u",rg_controls.pad[i]);fputc('\n',stderr);fflush(stderr);rg_controls.revision++;}
static int rg_key_valid(unsigned k){return k>7&&k<=254&&k!=VK_ESCAPE&&k!=VK_MENU&&k!=VK_F2&&k!=VK_F4&&k!=VK_F5&&k!=VK_F6&&k!=VK_LMENU&&k!=VK_RMENU;}
static void rg_controls_load(void){memcpy(rg_controls.key,rg_default_keys,sizeof rg_default_keys);memcpy(rg_controls.pad,rg_default_pad,sizeof rg_default_pad);rg_controls.audio=1;const char *v=getenv("RUNGUN_CONTROLS");if(v){unsigned x[20];char *e;unsigned n=0;while(n<20){unsigned long a=strtoul(v,&e,10);if(e==v||a>254)break;x[n++]=(unsigned)a;v=e;}if(n==20){rg_controls.device=x[0]<=17?x[0]:0;rg_controls.audio=x[1]<=2?x[1]:1;for(unsigned i=0;i<9;i++){if(rg_key_valid(x[i+2]))rg_controls.key[i]=x[i+2];if(x[i+11]<RG_PAD_BUTTON_COUNT)rg_controls.pad[i]=x[i+11];}}}rg_controls_log();}
static void rg_sdl_close(void){if(rg_sdl_pad&&rg_sdl_release)rg_sdl_release(rg_sdl_pad);rg_sdl_pad=NULL;if(rg_sdl){if(rg_sdl_quit_sub)rg_sdl_quit_sub(0x2000u|0x200u);FreeLibrary(rg_sdl);}rg_sdl=NULL;rg_sdl_count=0;rg_sdl_index=-1;}
static void rg_sdl_init(void){wchar_t path[32768];DWORD n=GetModuleFileNameW(NULL,path,32768);if(!n||n>=32768)return;while(n&&path[n-1]!=L'\\')n--;if(!n||n+9>=32768)return;wcscpy(path+n,L"SDL2.dll");rg_sdl=LoadLibraryW(path);if(!rg_sdl){fputs("LIVE_SDL unavailable; XInput fallback\n",stderr);return;}
#define RG_SDL_SYM(var,name) do{FARPROC fn=GetProcAddress(rg_sdl,name);if(!fn)goto fail;memcpy(&var,&fn,sizeof var);}while(0)
 RG_SDL_SYM(rg_sdl_init_sub,"SDL_InitSubSystem");RG_SDL_SYM(rg_sdl_quit_sub,"SDL_QuitSubSystem");RG_SDL_SYM(rg_sdl_num,"SDL_NumJoysticks");RG_SDL_SYM(rg_sdl_is,"SDL_IsGameController");RG_SDL_SYM(rg_sdl_name,"SDL_GameControllerNameForIndex");RG_SDL_SYM(rg_sdl_open,"SDL_GameControllerOpen");RG_SDL_SYM(rg_sdl_release,"SDL_GameControllerClose");RG_SDL_SYM(rg_sdl_attached,"SDL_GameControllerGetAttached");RG_SDL_SYM(rg_sdl_update,"SDL_GameControllerUpdate");RG_SDL_SYM(rg_sdl_button,"SDL_GameControllerGetButton");RG_SDL_SYM(rg_sdl_axis,"SDL_GameControllerGetAxis");RG_SDL_SYM(rg_sdl_events,"SDL_GameControllerEventState");
#undef RG_SDL_SYM
 if(rg_sdl_init_sub(0x2000u|0x200u))goto fail;rg_sdl_events(0);fputs("LIVE_SDL controller subsystem ready\n",stderr);return;
fail:rg_sdl_close();fputs("LIVE_SDL init failed; XInput fallback\n",stderr);}
static int rg_sdl_poll(unsigned *buttons){*buttons=0;if(!rg_sdl)return 0;rg_sdl_update();uint64_t t=GetTickCount64();if(t>=rg_sdl_next){rg_sdl_next=t+500;int old=rg_sdl_count;rg_sdl_count=0;int n=rg_sdl_num();for(int i=0;i<n&&rg_sdl_count<16;i++)if(rg_sdl_is(i)){int j=rg_sdl_count++;rg_sdl_indices[j]=i;const char *name=rg_sdl_name(i);snprintf(rg_sdl_names[j],sizeof rg_sdl_names[j],"%s",name?name:"SDL controller");}if(old!=rg_sdl_count){rg_controls.revision++;fprintf(stderr,"LIVE_SDL devices=%d\n",rg_sdl_count);}}
 int slot=rg_controls.device>=2?(int)rg_controls.device-2:0;int index=(rg_controls.device==1&&!(menu.open&&menu.page==4))||slot>=rg_sdl_count?-1:rg_sdl_indices[slot];if(rg_sdl_pad&&(!rg_sdl_attached(rg_sdl_pad)||rg_sdl_index!=index)){rg_sdl_release(rg_sdl_pad);rg_sdl_pad=NULL;rg_sdl_index=-1;}
 if(index>=0&&!rg_sdl_pad){static uint64_t retry;if(t>=retry){retry=t+250;rg_sdl_pad=rg_sdl_open(index);if(rg_sdl_pad){rg_sdl_index=index;fprintf(stderr,"LIVE_SDL selected=%d name=%s\n",slot,rg_sdl_names[slot]);}}}
 if(!rg_sdl_pad)return 0;for(unsigned i=0;i<RG_PAD_BUTTON_COUNT;i++)if(rg_sdl_button(rg_sdl_pad,(int)i))*buttons|=1u<<i;int x=rg_sdl_axis(rg_sdl_pad,0),y=rg_sdl_axis(rg_sdl_pad,1);if(x< -12000)*buttons|=1u<<13;if(x>12000)*buttons|=1u<<14;if(y< -12000)*buttons|=1u<<11;if(y>12000)*buttons|=1u<<12;return 1;}
static unsigned rg_xinput_buttons(WORD b,SHORT x,SHORT y){unsigned out=0;static const WORD flags[15]={XINPUT_GAMEPAD_A,XINPUT_GAMEPAD_B,XINPUT_GAMEPAD_X,XINPUT_GAMEPAD_Y,XINPUT_GAMEPAD_BACK,0,XINPUT_GAMEPAD_START,XINPUT_GAMEPAD_LEFT_THUMB,XINPUT_GAMEPAD_RIGHT_THUMB,XINPUT_GAMEPAD_LEFT_SHOULDER,XINPUT_GAMEPAD_RIGHT_SHOULDER,XINPUT_GAMEPAD_DPAD_UP,XINPUT_GAMEPAD_DPAD_DOWN,XINPUT_GAMEPAD_DPAD_LEFT,XINPUT_GAMEPAD_DPAD_RIGHT};for(unsigned i=0;i<15;i++)if(b&flags[i])out|=1u<<i;if(x< -12000)out|=1u<<13;if(x>12000)out|=1u<<14;if(y>12000)out|=1u<<11;if(y< -12000)out|=1u<<12;return out;}
static int rg_key_pressed(unsigned k){return !!(GetAsyncKeyState((int)k)&0x8000);}
static unsigned rg_keyboard_game(void){unsigned out=0;for(unsigned i=0;i<8;i++)if((i==7&&rg_controls.key[i]==VK_RETURN?rg_enter_for_game(rg_key_pressed(VK_RETURN),rg_key_pressed(VK_MENU)):rg_key_pressed(rg_controls.key[i])))out|=1u<<i;return out;}
static void rg_gamepad_apply(unsigned b,unsigned *mb,unsigned *keys,unsigned *coin){unsigned chord=(b&((1u<<4)|(1u<<6)))==((1u<<4)|(1u<<6));if(chord)*mb|=RG_M_TOGGLE;*mb|=(b&(1u<<11)?RG_M_UP:0)|(b&(1u<<12)?RG_M_DOWN:0)|(b&(1u<<13)?RG_M_LEFT:0)|(b&(1u<<14)?RG_M_RIGHT:0)|(b&1?RG_M_OK:0)|(b&2?RG_M_BACK:0);*keys|=rg_bound_game(b,rg_controls.pad);*coin|=!!(b&rg_bind_mask(rg_controls.pad[8]));if(chord){*keys&=~128u;*coin=0;}}
static const char *rg_controls_value(unsigned row,unsigned lang){static char key[64];static const char *pad_names[]={"A / Croix","B / Rond","X / Carré","Y / Triangle","Select / Share","Guide","Start / Options","L3","R3","L1","R1","D-pad Up","D-pad Down","D-pad Left","D-pad Right"};if(row==RG_MENU_DEVICE){if(!rg_controls.device)return rg_tr(lang,"Auto (clavier + manette)","Auto (keyboard + gamepad)");if(rg_controls.device==1)return rg_tr(lang,"Clavier","Keyboard");unsigned i=rg_controls.device-2;if(i<(unsigned)rg_sdl_count)return rg_sdl_names[i];return i==0?rg_tr(lang,"Manette (auto / XInput)","Gamepad (auto / XInput)"):rg_tr(lang,"Déconnectée","Disconnected");}if(row==RG_MENU_AUDIO_BUFFER){return rg_controls.audio==0?rg_tr(lang,"Faible (~43 ms)","Low (~43 ms)"):rg_controls.audio==2?rg_tr(lang,"Stable (~128 ms)","Stable (~128 ms)"):rg_tr(lang,"Normal (~85 ms)","Normal (~85 ms)");}if(row>=RG_MENU_BIND0&&row<=RG_MENU_BIND8){unsigned i=row-RG_MENU_BIND0;if(rg_controls.capture==i+1)return rg_tr(lang,"Appuyer... / Échap annule","Press... / Esc cancels");if(menu.page==4)return pad_names[rg_controls.pad[i]];unsigned v=rg_controls.key[i];UINT scan=MapVirtualKeyW(v,MAPVK_VK_TO_VSC);if(v==VK_LEFT||v==VK_RIGHT||v==VK_UP||v==VK_DOWN||v==VK_INSERT||v==VK_DELETE||v==VK_HOME||v==VK_END||v==VK_PRIOR||v==VK_NEXT)scan|=0x100;wchar_t w[32];if(GetKeyNameTextW((LONG)(scan<<16),w,32)>0&&WideCharToMultiByte(CP_UTF8,0,w,-1,key,sizeof key,NULL,NULL)>0)return key;snprintf(key,sizeof key,"VK %02X",v);return key;}return "";}
static void rg_controls_action(unsigned page,unsigned row,int d){if(row==RG_MENU_DEVICE){unsigned count=(unsigned)rg_sdl_count+2;if(count<3)count=3;rg_controls.device=rg_menu_step(rg_controls.device<count?rg_controls.device:0,count,d);rg_controls_log();}else if(row==RG_MENU_AUDIO_BUFFER){rg_controls.audio=rg_menu_step(rg_controls.audio,3,d);rg_controls_log();}else if(row==RG_MENU_BIND_RESET){if(page==4)memcpy(rg_controls.pad,rg_default_pad,sizeof rg_default_pad);else memcpy(rg_controls.key,rg_default_keys,sizeof rg_default_keys);rg_controls_log();}else if(row>=RG_MENU_BIND0&&row<=RG_MENU_BIND8){rg_controls.capture=row-RG_MENU_BIND0+1;rg_controls.capture_pad=page==4;rg_controls.armed=0;rg_controls.revision++;}}
static int rg_capture_binding(int focused,unsigned buttons){if(!rg_controls.capture)return 0;if(!focused)return 1;if(rg_key_pressed(VK_ESCAPE)&&rg_controls.armed){rg_controls.capture=0;rg_controls.revision++;return 1;}unsigned active=0;if(rg_controls.capture_pad)active=buttons;else for(unsigned k=8;k<255;k++)if(rg_key_valid(k)&&rg_key_pressed(k)){active=k;break;}if(!rg_controls.armed){if(!active&&!rg_key_pressed(VK_ESCAPE))rg_controls.armed=1;return 1;}if(active){unsigned i=rg_controls.capture-1;if(rg_controls.capture_pad){unsigned b=0;while(!(active&(1u<<b))&&b<RG_PAD_BUTTON_COUNT)b++;if(b<RG_PAD_BUTTON_COUNT)rg_controls.pad[i]=b;}else rg_controls.key[i]=active;rg_controls.capture=0;rg_controls_log();menu.block=1;}return 1;}
#endif
#endif
