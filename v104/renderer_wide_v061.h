#ifndef RG_WIDE_V061_H
#define RG_WIDE_V061_H
#include "display_geometry_v058.h"
#define RG_WIDE_W 512
#define RG_WIDE_PAD 64
#define RG_WIDE_PIXELS (RG_WIDE_W*RG_H)
_Static_assert(RG_VISIBLE_W+2*RG_WIDE_PAD==RG_WIDE_W,"wide center");
int rg_render_wide(const uint8_t*,size_t,const uint8_t*,const uint8_t*,const uint8_t*,uint8_t*);
static inline RGDisplayRect rg_display_rect_wide(int w,int h){
 RGDisplayRect r={0,0,0,0};if(w<=0||h<=0)return r;
 if((int64_t)w*9>(int64_t)h*16){r.h=h;r.w=(int)((int64_t)h*16/9);}else{r.w=w;r.h=(int)((int64_t)w*9/16);}
 if(r.w<=0||r.h<=0)return (RGDisplayRect){0,0,0,0};
 r.x=(w-r.w)/2;r.y=(h-r.h)/2;return r;
}
#endif
