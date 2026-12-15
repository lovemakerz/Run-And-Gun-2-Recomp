/* K054539 reference copyright Olivier Galibert, BSD-3-Clause.
   K054539 output clock: 2*(38+reg227)*48000/14400 transitions/s.
   Native scheduler tick policy: 6M ticks/s. No guessed IRQ acknowledgements.
   Reference: MAME k054539.cpp, BSD-3-Clause. */
#ifndef GX_PCM_TIMER_H
#define GX_PCM_TIMER_H
#include <stdint.h>
typedef struct {uint32_t phase;unsigned configured,level;uint64_t transitions,rises;} GXPcmTimer;
static inline void gx_pcm_timer_write(GXPcmTimer *s,unsigned reg,uint8_t v){if(reg==0x227){s->phase=s->level=0;s->configured=1;}if(reg==0x22f&&!(v&0x20))s->level=0;}
static inline unsigned gx_pcm_timer_tick(GXPcmTimer *s,uint8_t rate,uint8_t enable){
 if(!s->configured)return 0;
 s->phase+=20u*(38u+rate);
 if(s->phase<18000000u)return 0;
 s->phase-=18000000u;
 if(!(enable&0x20))return 0;
 s->level^=1;s->transitions++;if(s->level)s->rises++;return s->level;
}
#endif
