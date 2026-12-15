#ifndef RUNGUN_DISPLAY_GEOMETRY_V058_H
#define RUNGUN_DISPLAY_GEOMETRY_V058_H
#include "renderer_v029.h"
/* Raw renderer remains 416x224. Historical captures have a 32-column right margin.
   Correct the display aspect (not the internal raster) to the original 4:3 CRT. */
#define RG_VISIBLE_W 384
#define RG_VISIBLE_H RG_H
#define RG_WINDOW_W 768
#define RG_WINDOW_H 576
_Static_assert(RG_VISIBLE_W <= RG_W && RG_VISIBLE_H == RG_H, "source bounds");
typedef struct {int x,y,w,h;} RGDisplayRect;
static inline RGDisplayRect rg_display_rect(int w,int h){
 RGDisplayRect r={0,0,0,0};
 if(w<=0||h<=0)return r;
 r.w=w;r.h=(int)((int64_t)w*3/4);
 if(r.h>h || (int64_t)w*3>(int64_t)h*4){r.h=h;r.w=(int)((int64_t)h*4/3);}
 if(r.w<=0||r.h<=0)return (RGDisplayRect){0,0,0,0};
 r.x=(w-r.w)/2;r.y=(h-r.h)/2;return r;
}
static inline unsigned rg_display_source_x(unsigned x){return x*RG_VISIBLE_W/RG_WINDOW_W;}
static inline unsigned rg_display_source_y(unsigned y){return y*RG_VISIBLE_H/RG_WINDOW_H;}
#endif
