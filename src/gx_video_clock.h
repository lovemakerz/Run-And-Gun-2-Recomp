/* CPU-facing GX type4 scan timing and sprite DMA buffer, not a renderer.
   Driver behaviour checked in MAME 0.289 konamigx.cpp / konamigx_v.cpp
   (BSD-3-Clause). CCU register map documented by Angelo Salese.
   Scheduling uses the current estimated 4-cycle main-CPU tick. */
#ifndef GX_VIDEO_CLOCK_H
#define GX_VIDEO_CLOCK_H
#include <stdint.h>
#include <string.h>
typedef struct {
 uint8_t ccu[16],sync,pixel_select,dma_enabled,monitor_phase,sprite_buffer[0x1000];
 unsigned htotal,vtotal,x,y,pixel_phase,dma_remaining;
 uint64_t frames,vblanks,dma_started,dma_completed,dma_copied;
} GXVideoClock;
static inline void gx_video_init(GXVideoClock *s){memset(s,0,sizeof *s);s->htotal=512;s->vtotal=264;s->pixel_select=1;}
static inline void gx_video_mask(GXVideoClock *s,unsigned value){if(value&0x80)s->sync|=(uint8_t)(value&31);}
static inline void gx_video_ccu_write(GXVideoClock *s,unsigned reg,uint8_t v,unsigned *pending){
 reg&=15;s->ccu[reg]=v;
 if(reg<2)s->htotal=(((unsigned)s->ccu[0]<<8|s->ccu[1])&1023)+1;
 if(reg==8||reg==9)s->vtotal=(((unsigned)s->ccu[8]<<8|s->ccu[9])&511)+1;
 if(reg==14){*pending&=~(1u<<1);s->sync|=0x20;}
 if(reg==15){*pending&=~(1u<<2);s->sync|=0x40;}
}
static inline uint8_t gx_video_ccu_read(const GXVideoClock *s,unsigned reg){reg&=15;unsigned counter=(s->y-s->vtotal)&511;return reg==14?(uint8_t)(counter>>8):reg==15?(uint8_t)counter:s->ccu[reg];}
static inline void gx_video_tick(GXVideoClock *s,unsigned mask,unsigned *pending,uint8_t *status,const uint8_t *sprites){
 if(s->dma_remaining&&!--s->dma_remaining){s->dma_completed++;*status&=(uint8_t)~2;if((mask&0x84)==0x84||(s->sync&4)){s->sync&=(uint8_t)~4;*status&=(uint8_t)~0x80;*pending|=1u<<3;}}
 static const unsigned clocks[4]={6,8,12,16};
 s->pixel_phase+=clocks[s->pixel_select&3];s->x+=s->pixel_phase/6;s->pixel_phase%=6;
 while(s->x>=s->htotal){
  s->x-=s->htotal;if(++s->y>=s->vtotal){s->y=0;s->frames++;}
  if(s->y==16)s->monitor_phase^=1;
  if(s->y==240){
   s->vblanks++;s->sync&=(uint8_t)~0x20;
   if((mask&0x81)==0x81||(s->sync&1)){s->sync&=(uint8_t)~1;*pending|=1u<<1;}
   /* Run and Gun 2's type4 path uses 64us, independently of dotclock.
      At 24MHz / 4 estimated cycles this is 384 scheduler ticks.
      The generic 288/384us delay stalls the team-selection animation. */
   *status|=2;s->dma_started++;s->dma_remaining=384;
   if(s->dma_enabled){memcpy(s->sprite_buffer,sprites,sizeof s->sprite_buffer);s->dma_copied++;}
  }else if(s->y<240&&(s->sync&0x40)){
   s->sync&=(uint8_t)~0x40;
   if((mask&0x82)==0x82||(s->sync&2)){s->sync&=(uint8_t)~2;*pending|=1u<<2;}
  }
 }
}
#endif
