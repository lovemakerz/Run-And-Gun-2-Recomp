#ifndef RG_MENU_V088_H
#define RG_MENU_V088_H
 #include "resolution_v077.h"
/* Pure menu state, independent of the emulated board and presentation. */
enum { RG_MENU_PRESET,RG_MENU_RESUME,RG_MENU_ASPECT,RG_MENU_RESOLUTION,RG_MENU_CRT,RG_MENU_STRENGTH,RG_MENU_GRID,RG_MENU_SCREEN,RG_MENU_VOLUME,RG_MENU_SERVICE,RG_MENU_LANGUAGE,RG_MENU_RESET,RG_MENU_QUIT,RG_MENU_GRAPHICS,RG_MENU_CONTROLS,RG_MENU_BACK,RG_MENU_DEVICE,RG_MENU_KEYBOARD,RG_MENU_PADMAP,RG_MENU_BIND0,RG_MENU_BIND1,RG_MENU_BIND2,RG_MENU_BIND3,RG_MENU_BIND4,RG_MENU_BIND5,RG_MENU_BIND6,RG_MENU_BIND7,RG_MENU_BIND8,RG_MENU_BIND_RESET,RG_MENU_AUDIO_BUFFER,RG_MENU_VSYNC,RG_MENU_MP_CAP,RG_MENU_COUNT };
enum { RG_CRT_OFF,RG_CRT_SOFT,RG_CRT_ARCADE,RG_CRT_PVM,RG_CRT_SHADOW,RG_CRT_CURVED,RG_CRT_APERTURE,RG_CRT_PI,RG_CRT_NES,RG_CRT_COMPOSITE,RG_CRT_SVIDEO,RG_CRT_SCANLINES,RG_CRT_GEOM_DELUXE,RG_CRT_GUEST,RG_CRT_GUEST_HD,RG_CRT_GUEST_NTSC,RG_CRT_ROYALE,RG_CRT_COUNT };
enum { RG_M_TOGGLE=1,RG_M_UP=2,RG_M_DOWN=4,RG_M_LEFT=8,RG_M_RIGHT=16,RG_M_OK=32,RG_M_BACK=64,RG_M_QUIT_CLICK=128 };
typedef struct {unsigned open,row,prev,block,crt,strength,volume,resolution,crt_grid,language,shader_mask;unsigned quit,confirm,service_confirm,custom,page,vsync,mp_cap;} RGMenu;
static inline unsigned rg_menu_clamp(unsigned n,unsigned max,unsigned fallback){return n<=max?n:fallback;}
static inline unsigned rg_menu_step(unsigned v,unsigned count,int d){return d<0?(v+count-1)%count:(v+1)%count;}
static inline unsigned rg_menu_shader_step(unsigned mode,unsigned mask,int d){
 if(mode>=RG_CRT_COUNT)mode=RG_CRT_PVM;
 for(unsigned i=0;i<RG_CRT_COUNT;i++){mode=rg_menu_step(mode,RG_CRT_COUNT,d);if(mode<12u||(mask&(1u<<mode)))return mode;}return RG_CRT_PVM;
}
static inline unsigned rg_menu_percent(unsigned v,int d){return d<0?(v>=10?v-10:0):(v<=90?v+10:100);}
static inline const char *rg_crt_name(unsigned mode){static const char *const names[]={"Desactive","CRT doux","CRT RGB","CRT net","CRT Shadow Mask","CRT Courbe","CRT Glow","CRT leger","CRT Mini","Composite analogique","S-Video analogique","Scanlines pures","CRT Geom Deluxe","CRT Guest Advanced","CRT Guest Advanced HD","CRT Guest Advanced NTSC","CRT Royale"};return names[mode<RG_CRT_COUNT?mode:0];}
/* Preset identity is based on actual graphics settings, never audio/language.
 * HD uses its own shader parameters; the old strength/grid values are inactive. */
enum { RG_PRESET_WIDE_ORIGINAL, RG_PRESET_WIDE_HD, RG_PRESET_43_ORIGINAL, RG_PRESET_43_HD, RG_PRESET_CUSTOM };
static inline const char *rg_graphics_preset_name(unsigned p){
 static const char *const names[]={"16:9 Original style","16:9 HD","4:3 Original style","4:3 HD","Custom"};return names[p<RG_PRESET_CUSTOM?p:RG_PRESET_CUSTOM];
}
static inline int rg_graphics_preset_available(const RGMenu *m,unsigned p){
 return p<RG_PRESET_CUSTOM&&(!(p&1u)||(m->shader_mask&(1u<<RG_CRT_GUEST_HD)));
}
static inline unsigned rg_graphics_preset_current(const RGMenu *m,unsigned aspect,int fullscreen){
 if(m->custom||m->mp_cap||!fullscreen||aspect>1)return RG_PRESET_CUSTOM;
 unsigned p=aspect?RG_PRESET_WIDE_ORIGINAL:RG_PRESET_43_ORIGINAL;
 if(m->crt==RG_CRT_PVM&&m->resolution==1&&m->strength==70&&m->crt_grid==0)return p;
 if(m->crt==RG_CRT_GUEST_HD&&m->resolution==3&&rg_graphics_preset_available(m,p+1))return p+1;
 return RG_PRESET_CUSTOM;
}
static inline int rg_graphics_preset_apply(RGMenu *m,unsigned *aspect,unsigned p){
 if(!rg_graphics_preset_available(m,p))return 0;
 *aspect=p<2?1:0;m->resolution=(p&1u)?3:1;m->crt=(p&1u)?RG_CRT_GUEST_HD:RG_CRT_PVM;
 m->strength=(p&1u)?100:70;m->crt_grid=0;m->mp_cap=0;m->custom=0;return 1;
}
static inline unsigned rg_graphics_preset_step(const RGMenu *m,unsigned current,int d){
 unsigned p=current<RG_PRESET_CUSTOM?current:(d<0?0:3);
 for(unsigned i=0;i<4;i++){p=rg_menu_step(p,4,d);if(rg_graphics_preset_available(m,p))return p;}return RG_PRESET_WIDE_ORIGINAL;
}
/* Return action: 1 settings changed, 2 fullscreen, 3 reset, 4 quit, 5 resume, 6 service, 7 preset (ensure fullscreen). */
static inline unsigned rg_menu_legacy_input(RGMenu *m,unsigned buttons,unsigned *aspect,int fullscreen){
 unsigned edge=buttons&~m->prev;m->prev=buttons;
 if(m->service_confirm){if(edge&(RG_M_BACK|RG_M_TOGGLE)){m->service_confirm=0;return 0;}if(edge&RG_M_OK){m->service_confirm=0;m->open=0;m->block=1;return 6;}return 0;}
 if(edge&RG_M_TOGGLE){if(m->open&&m->confirm){m->confirm=0;return 0;}m->open=!m->open;m->confirm=0;m->block=1;return m->open?0:5;}
 if(!m->open)return 0;
 if(edge&RG_M_BACK){if(m->confirm){m->confirm=0;return 0;}m->open=0;m->block=1;return 5;}
 if(m->confirm){
  /* A confirmation starts on Cancel. Direction and OK in the same poll cannot exit. */
  if(edge&(RG_M_LEFT|RG_M_RIGHT|RG_M_UP|RG_M_DOWN)){m->confirm=(edge==RG_M_LEFT)?2:1;return 0;}
  if(edge==RG_M_QUIT_CLICK||(edge==RG_M_OK&&m->confirm==2)){m->quit=1;return 4;}
  if(edge&RG_M_OK)m->confirm=0;
  return 0;
 }
 if(edge&RG_M_UP)m->row=rg_menu_step(m->row,RG_MENU_COUNT,-1);
 if(edge&RG_M_DOWN)m->row=rg_menu_step(m->row,RG_MENU_COUNT,1);
 int d=(edge&RG_M_LEFT)?-1:(edge&(RG_M_RIGHT|RG_M_OK))?1:0;if(!d)return 0;
 switch(m->row){
 case RG_MENU_PRESET:{unsigned p=rg_graphics_preset_step(m,rg_graphics_preset_current(m,*aspect,fullscreen),d);return rg_graphics_preset_apply(m,aspect,p)?7:0;}
 case RG_MENU_RESUME:if(edge&RG_M_OK){m->open=0;m->block=1;return 5;}break;
 case RG_MENU_ASPECT:*aspect=rg_menu_step(*aspect,3,d);m->custom=1;return 1;
 case RG_MENU_RESOLUTION:m->resolution=1+rg_menu_step(rg_valid_resolution(m->resolution)-1,RG_HD_MAX_SCALE,d);m->custom=1;return 1;
 case RG_MENU_CRT:m->crt=rg_menu_shader_step(m->crt,m->shader_mask,d);m->custom=1;return 1;
 case RG_MENU_STRENGTH:if(m->crt>=12u)break;unsigned v=rg_menu_percent(m->strength,d);if(v==m->strength)break;m->strength=v;m->custom=1;return 1;
 case RG_MENU_GRID:if(m->crt>=12u)break;m->crt_grid=rg_menu_step(m->crt_grid,2,d);m->custom=1;return 1;
 case RG_MENU_SCREEN:return 2;
 case RG_MENU_VSYNC:m->vsync=rg_menu_step(m->vsync,3,d);return 1;
 case RG_MENU_MP_CAP:m->mp_cap=rg_menu_step(m->mp_cap,3,d);m->custom=1;return 1;
 case RG_MENU_VOLUME:m->volume=rg_menu_percent(m->volume,d);return 1;
 case RG_MENU_SERVICE:if(edge&RG_M_OK)m->service_confirm=1;break;
 case RG_MENU_LANGUAGE:m->language=rg_menu_step(m->language<3?m->language:0,3,d);return 1;
 case RG_MENU_RESET:if(edge&RG_M_OK){rg_graphics_preset_apply(m,aspect,RG_PRESET_WIDE_ORIGINAL);m->volume=100;m->vsync=0;return 3;}break;
 case RG_MENU_QUIT:if(edge&RG_M_OK)m->confirm=1;break;
 default:break;
 }return 0;
}
/* Visible rows are explicit: existing action IDs remain stable. */
static inline const unsigned *rg_page_rows(unsigned page,unsigned *n){
 static const unsigned main[]={RG_MENU_PRESET,RG_MENU_RESUME,RG_MENU_GRAPHICS,RG_MENU_CONTROLS,RG_MENU_VOLUME,RG_MENU_AUDIO_BUFFER,RG_MENU_SERVICE,RG_MENU_LANGUAGE,RG_MENU_RESET,RG_MENU_QUIT};
 static const unsigned graphics[]={RG_MENU_PRESET,RG_MENU_ASPECT,RG_MENU_RESOLUTION,RG_MENU_CRT,RG_MENU_STRENGTH,RG_MENU_GRID,RG_MENU_MP_CAP,RG_MENU_SCREEN,RG_MENU_VSYNC,RG_MENU_BACK};
 static const unsigned controls[]={RG_MENU_DEVICE,RG_MENU_KEYBOARD,RG_MENU_PADMAP,RG_MENU_BACK};
 static const unsigned keyboard[]={RG_MENU_BIND0,RG_MENU_BIND1,RG_MENU_BIND2,RG_MENU_BIND3,RG_MENU_BIND4,RG_MENU_BIND5,RG_MENU_BIND6,RG_MENU_BIND7,RG_MENU_BIND8,RG_MENU_BIND_RESET,RG_MENU_BACK};
 static const unsigned padmap[]={RG_MENU_BIND0,RG_MENU_BIND1,RG_MENU_BIND2,RG_MENU_BIND3,RG_MENU_BIND4,RG_MENU_BIND5,RG_MENU_BIND6,RG_MENU_BIND7,RG_MENU_BIND8,RG_MENU_BIND_RESET,RG_MENU_BACK};
 switch(page){case 1:*n=sizeof graphics/sizeof *graphics;return graphics;case 2:*n=sizeof controls/sizeof *controls;return controls;case 3:*n=sizeof keyboard/sizeof *keyboard;return keyboard;case 4:*n=sizeof padmap/sizeof *padmap;return padmap;default:*n=sizeof main/sizeof *main;return main;}
}
static inline void rg_page_back(RGMenu *m){if(m->page>=3){m->row=m->page==3?RG_MENU_KEYBOARD:RG_MENU_PADMAP;m->page=2;}else{m->row=m->page==1?RG_MENU_GRAPHICS:RG_MENU_CONTROLS;m->page=0;}}
static inline unsigned rg_menu_input(RGMenu *m,unsigned buttons,unsigned *aspect,int fullscreen){
 unsigned edge=buttons&~m->prev;unsigned original_buttons=buttons;
 if(!m->open||m->confirm||m->service_confirm||(edge&RG_M_TOGGLE)){
  unsigned a=rg_menu_legacy_input(m,buttons,aspect,fullscreen);
  if(m->open){if(m->page>4)m->page=0;unsigned n;const unsigned *rows=rg_page_rows(m->page,&n);unsigned i=0;while(i<n&&rows[i]!=m->row)i++;if(i==n)m->row=rows[0];}return a;
 }
 if(m->page&&(edge&RG_M_BACK)){m->prev=buttons;rg_page_back(m);return 0;}
 if(edge&(RG_M_UP|RG_M_DOWN)){unsigned n;const unsigned *rows=rg_page_rows(m->page,&n);unsigned i=0;while(i+1<n&&rows[i]!=m->row)i++;m->row=rows[rg_menu_step(i,n,(edge&RG_M_UP)?-1:1)];m->prev=original_buttons;return 0;}
 if(edge&(RG_M_OK|RG_M_LEFT|RG_M_RIGHT)){
  /* Ignore ambiguous simultaneous activation / adjustment. */
  unsigned activate=edge&(RG_M_OK|RG_M_LEFT|RG_M_RIGHT);
  if(activate&(activate-1u)){m->prev=original_buttons;return 0;}
  unsigned row=m->row;
  if(row==RG_MENU_GRAPHICS||row==RG_MENU_CONTROLS||row==RG_MENU_KEYBOARD||row==RG_MENU_PADMAP||row==RG_MENU_BACK){
   m->prev=original_buttons;if(row==RG_MENU_BACK){rg_page_back(m);return 0;}m->page=row==RG_MENU_GRAPHICS?1:row==RG_MENU_CONTROLS?2:row==RG_MENU_KEYBOARD?3:4;unsigned n;m->row=rg_page_rows(m->page,&n)[0];return 0;
  }
  if(row==RG_MENU_DEVICE||row==RG_MENU_AUDIO_BUFFER||row==RG_MENU_BIND_RESET||(row>=RG_MENU_BIND0&&row<=RG_MENU_BIND8)){
   m->prev=original_buttons;return (edge&RG_M_LEFT)?9:8;
  }
 }
 unsigned action=rg_menu_legacy_input(m,buttons,aspect,fullscreen);m->prev=original_buttons;return action;
}
#endif
