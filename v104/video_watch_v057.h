#ifndef RG_VIDEO_WATCH_V057_H
#define RG_VIDEO_WATCH_V057_H
#include <stddef.h>
#include <stdint.h>
/* All RGB components <=8: effectively black. Do not mask real game frames. */
typedef struct {unsigned samples,dark,runs,isolated,longest,run,had_light;} RGVideoWatch;
static inline int rg_frame_dark(const uint8_t *rgb,size_t n){for(size_t i=0;i<n;i++)if(rgb[i]>8)return 0;return 1;}
static inline void rg_video_observe(RGVideoWatch *s,int dark){
 s->samples++;
 if(dark){s->dark++;if(!s->run)s->runs++;s->run++;if(s->run>s->longest)s->longest=s->run;}
 else {if(s->had_light&&s->run==1)s->isolated++;s->run=0;s->had_light=1;}
}
#endif
