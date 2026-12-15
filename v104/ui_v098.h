#ifndef RG_UI_V098_H
#define RG_UI_V098_H
#include "language_v088.h"
#include <stdint.h>
/* All coordinates are in the parent client area; drawing and hit testing share geometry. */
typedef struct {int x,y,w,h,font,top,step,footer,arrow,gap; unsigned page,count;} RGMenuLayout;
/* Extra space separates meaningful groups, never creates selectable rows. */
static inline int rg_menu_group_start(unsigned page,unsigned i){
 if(page==0)return i==1||i==2||i==4||i==6||i==9;
 if(page==1)return i==1||i==4||i==7||i==9;
 if(page==2)return i==1||i==3;
 return i==4||i==7||i==9||i==10;
}
static inline int rg_menu_row_y(RGMenuLayout l,unsigned i){int y=l.top+(int)i*l.step;for(unsigned j=0;j<=i;j++)if(rg_menu_group_start(l.page,j))y+=l.gap;return y;}
static inline RGMenuLayout rg_menu_layout_page(int w,int h,unsigned page){
 RGMenuLayout l={0};l.page=page;rg_page_rows(page,&l.count);
 l.w=w>840?800:w-20;l.h=h>740?700:h-16;
 if(l.w<200||l.h<180){l.w=l.h=0;return l;}
 l.x=(w-l.w)/2;l.y=(h-l.h)/2;l.font=l.h/27;if(l.font<10)l.font=10;if(l.font>24)l.font=24;
 l.gap=l.font/3;if(l.gap<2)l.gap=2;
 l.top=l.y+3*l.font+20;l.footer=l.y+l.h-l.font-14;l.arrow=l.font+8;
 int gaps=0;for(unsigned i=0;i<l.count;i++)gaps+=rg_menu_group_start(page,i);
 l.step=(l.footer-8-l.top-gaps*l.gap)/(int)l.count;
 if(l.step<l.font+2){l.font=l.step-2;if(l.font<7)l.font=7;}
 if(l.step<=0)l.w=l.h=0;
 return l;
}
static inline RGMenuLayout rg_menu_layout(int w,int h){return rg_menu_layout_page(w,h,0);}
static inline int rg_menu_adjustable(unsigned row){return row==RG_MENU_PRESET||(row>=RG_MENU_ASPECT&&row<=RG_MENU_VOLUME)||row==RG_MENU_LANGUAGE||row==RG_MENU_DEVICE||row==RG_MENU_AUDIO_BUFFER||row==RG_MENU_VSYNC||row==RG_MENU_MP_CAP;}
static inline int rg_menu_row_at(RGMenuLayout l,int x,int y){
 if(!l.w||l.step<=0||x<l.x+8||x>=l.x+l.w-8)return -1;
 unsigned n;const unsigned *rows=rg_page_rows(l.page,&n);
 for(unsigned j=0;j<n;j++){int yy=rg_menu_row_y(l,j);if(y>=yy&&y<yy+l.step)return (int)rows[j];}return -1;
}
typedef struct {int x,y;unsigned valid;} RGMousePosition;
static inline void rg_mouse_anchor(RGMousePosition *p,int x,int y){p->x=x;p->y=y;p->valid=1;}
static inline int rg_mouse_motion(RGMousePosition *p,int x,int y){int moved=p->valid&&(p->x!=x||p->y!=y);rg_mouse_anchor(p,x,y);return moved;}
typedef struct {int row;unsigned button;} RGMouseAction;
static inline RGMouseAction rg_mouse_hit(RGMenuLayout l,int x,int y,int confirm,int right){
 RGMouseAction a={-1,0};if(right){a.button=RG_M_BACK;return a;}if(!l.w)return a;
 if(confirm){
  int mid=l.x+l.w/2;
  if(x>=l.x+12&&x<l.x+l.w-12&&y>=l.footer&&y<l.y+l.h-5){
   if(x<mid-4)a.button=confirm==2?RG_M_QUIT_CLICK:RG_M_OK;
   else if(x>=mid+4)a.button=RG_M_BACK;
  }return a;
 }
 a.row=rg_menu_row_at(l,x,y);if(a.row<0)return a;
 a.button=RG_M_OK;
 if(rg_menu_adjustable((unsigned)a.row))a.button=(x>=l.x+l.w/2&&x<l.x+l.w/2+l.arrow)?RG_M_LEFT:RG_M_RIGHT;
 return a;
}
/* Mouse clicks are discrete events; do not corrupt held keyboard/gamepad edge state. */
static inline unsigned rg_mouse_apply(RGMenu *m,RGMouseAction a,unsigned *aspect,int fullscreen){
 if(!m->open||!a.button)return 0;
 if(a.row>=0){if(m->confirm||m->service_confirm||(unsigned)a.row>=RG_MENU_COUNT)return 0;m->row=(unsigned)a.row;}
 unsigned prev=m->prev;m->prev=0;unsigned action=rg_menu_input(m,a.button,aspect,fullscreen);m->prev=prev;return action;
}
#define RG_STARTUP_HINT_NS UINT64_C(5000000000)
static inline int rg_startup_hint_visible(uint64_t start,uint64_t now,int menu_open){return start&&now>=start&&now-start<RG_STARTUP_HINT_NS&&!menu_open;}
static inline const char *rg_startup_title(unsigned lang){return rg_tr(lang,"OUVRIR LE MENU","OPEN THE MENU");}
static inline const char *rg_startup_help(unsigned lang){return rg_tr(lang,"START + SELECT ou Échap","START + SELECT or Esc");}
#endif
