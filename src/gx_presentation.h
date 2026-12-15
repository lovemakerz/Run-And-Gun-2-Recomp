#ifndef GX_PRESENTATION_H
#define GX_PRESENTATION_H
#include <stdint.h>
typedef struct {int x,y,w,h;} GXViewport;
static inline GXViewport gx_viewport(int aw,int ah,unsigned source_width,unsigned fullscreen){
 GXViewport v={0,0,0,0};ah-=fullscreen?0:26;if(aw<=0||ah<=0)return v;
 int n=source_width==512?16:4,d=source_width==512?9:3;
 v.w=aw;v.h=(int)((int64_t)aw*d/n);
 if(v.h>ah){v.h=ah;v.w=(int)((int64_t)ah*n/d);}
 v.x=(aw-v.w)/2;v.y=(ah-v.h)/2;return v;
}
#endif
