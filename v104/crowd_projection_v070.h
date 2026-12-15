#ifndef RG_CROWD_PROJECTION_V070_H
#define RG_CROWD_PROJECTION_V070_H
#include <stdint.h>
static inline unsigned rg_crowd_be16(const uint8_t *p){return ((unsigned)p[0]<<8)|p[1];}
static inline unsigned rg_crowd_be32(const uint8_t *p){return (rg_crowd_be16(p)<<16)|rg_crowd_be16(p+2);}
static inline int rg_crowd_s16(unsigned x){x&=65535u;return x>=32768u?(int)x-65536:(int)x;}
/* The original projector uses MULS for negative displacement, MULU for
   positive, followed by LSL.L #3 and SWAP. Unsigned arithmetic implements
   the 68000 wrap exactly, including negative products. */
static inline unsigned rg_crowd_center(unsigned world_x,unsigned camera_x,unsigned factor){
 int delta=rg_crowd_s16(world_x-camera_x);
 uint32_t product=delta<0?(uint32_t)(delta*rg_crowd_s16(factor)):(uint32_t)delta*(factor&65535u);
 return (((product<<3)>>16)+256u)&65535u;
}
static inline int rg_crowd_other_x(unsigned camera,unsigned factor,unsigned center,unsigned source,unsigned *other){
 unsigned near_world_x=camera>0x2a0u?0x52cu:0x14u,far_world_x=camera>0x2a0u?0x14u:0x52cu;
 if(camera>0x540u||rg_crowd_center(near_world_x,camera,factor)!=center)return 0;
 unsigned target=rg_crowd_center(far_world_x,camera,factor);
 *other=(target-(source-center))&65535u;
 return 1;
}
/* Only eight of the original nine primary stands, not the ninth group
   which already has its own opposite-side counterpart. */
static inline int rg_crowd_source(unsigned base,unsigned object){
 return base>=0x380000u&&base<=0x39fe00u&&object>=base+6u*32u&&object<base+14u*32u&&((object-base)&31u)==0;
}
static inline int rg_crowd_is_asset(unsigned code,unsigned attr){return code>=0x4b00u&&code<0x4e00u&&attr==0x18u;}
#endif
