#ifndef RG_SPRITE_TRACE_V068_H
#define RG_SPRITE_TRACE_V068_H
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
unsigned rg_live_sprite_limit(unsigned site,unsigned old,unsigned value);
void rg_trace_projection(unsigned frame,unsigned site,unsigned old,unsigned bound,unsigned value,unsigned a0,unsigned a1,unsigned a5);
void rg_trace_write(unsigned frame,unsigned bank,unsigned address,unsigned size,unsigned pc,unsigned a0,unsigned a5);
void rg_trace_dma(unsigned frame,unsigned bank);
typedef struct {unsigned active,flags,code,attr,raw_x,raw_y;int x,y,w,h;unsigned plotted,visible,status;} RGSpriteTrace;
/* Status: 0 inactive, 1 attribute rejected, 2 clipped/zero size,
   3 transparent, 4 covered by other layers, 5 visible. */
int rg_render_wide_trace_v068(const uint8_t*,size_t,const uint8_t*,const uint8_t*,const uint8_t*,uint8_t*,unsigned,unsigned*,unsigned,RGSpriteTrace*);
#endif
