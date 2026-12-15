/* Native data-path helpers for statically translated TMS57002 programs.
   Semantics inspected in MAME 0.289, Olivier Galibert, BSD-3-Clause.
   No opcode fetch/decode/interpret loop is present here. */
#ifndef GX_DSP_RUNTIME_H
#define GX_DSP_RUNTIME_H
#include <stdint.h>
#include <stdbool.h>
#include "tms57002_loader.h"
enum {ST1_MOV=0x40,ST1_MOVM=0x20,ST1_AOV=1};
static inline uint32_t gx_dsp_acc_out(const GXDSP *s){return s->st1&4?s->aacc<<7:s->aacc;}
static inline uint32_t gx_dsp_input_scale(const GXDSP *s,uint32_t v){return s->st1&2?(uint32_t)((int32_t)v>>1):v;}
static inline void gx_dsp_acc_write(GXDSP *s,int64_t v){if(v<INT32_MIN||v>INT32_MAX){s->st1|=ST1_AOV;if(s->st1&8)v=v<INT32_MIN?INT32_MIN:INT32_MAX;}s->aacc=(uint32_t)v;}
static inline int gx_dsp_finish(GXDSP *s,unsigned next){if(s->repeat)s->repeat--;else s->pc=next;if(s->repeat_next){s->repeat=s->repeat_next;s->repeat_next=0;}s->steps++;return s->error?-3:1;}
static inline uint8_t gx_dsp_ext_read(GXDSP *s,uint32_t a){if(a>=sizeof s->external){s->error=1;return 0;}return s->external[a];}
static inline void gx_dsp_ext_write(GXDSP *s,uint32_t a,uint8_t v){if(a>=sizeof s->external)s->error=1;else s->external[a]=v;}
#include "dsp_math_reference.h"
static inline unsigned gx_dsp_daddr(GXDSP *s,unsigned immediate,unsigned direct){return (s->st1&0x100000)?((direct?immediate:s->id)+s->ba1)&31:((direct?immediate:s->id)+s->ba0)&255;}
static inline uint32_t gx_dsp_data(GXDSP *s,unsigned immediate,unsigned direct){unsigned a=gx_dsp_daddr(s,immediate,direct);return s->st1&0x100000?s->dmem1[a]:s->dmem0[a];}
static inline void gx_dsp_data_write(GXDSP *s,unsigned immediate,unsigned direct,uint32_t value){unsigned a=gx_dsp_daddr(s,immediate,direct);if(s->st1&0x100000)s->dmem1[a]=value;else s->dmem0[a]=value;}
static inline uint32_t gx_dsp_coeff(GXDSP *s,unsigned immediate,unsigned direct){
 unsigned a=(direct?immediate:s->ca)&255;
 if(a==s->sa&&s->update_head!=s->update_tail)s->update_active=1;
 if(s->update_active){s->coeff[a]=s->update[s->update_tail];s->update_tail=(s->update_tail+1)&15;if(s->update_head==s->update_tail)s->update_active=0;return s->coeff[a];}
 uint32_t v=s->coeff[a];unsigned mode=(s->st1>>18)&3;return mode==1?v&0xffff0000u:mode==2?v<<16:v;
}
static inline int64_t gx_dsp_output(GXDSP *s){
 static const int64_t rounding[5]={0,INT64_C(1)<<15,INT64_C(1)<<23,INT64_C(1)<<17,INT64_C(1)<<31};
 static const uint64_t mask[5]={UINT64_MAX,UINT64_MAX-65535,UINT64_MAX-16777215,UINT64_MAX-262143,UINT64_MAX-UINT32_MAX};
 unsigned rnd=(s->st1>>15)&7;if(rnd>4)rnd=0;unsigned mode=(s->st1>>11)&3;
 if(s->st1&ST1_MOVM){switch(mode){case 0:return gx_macc_to_output_0s(s,rounding[rnd],mask[rnd]);case 1:return gx_macc_to_output_1s(s,rounding[rnd],mask[rnd]);case 2:return gx_macc_to_output_2s(s,rounding[rnd],mask[rnd]);default:return gx_macc_to_output_3s(s,rounding[rnd],mask[rnd]);}}
 switch(mode){case 0:return gx_macc_to_output_0(s,rounding[rnd],mask[rnd]);case 1:return gx_macc_to_output_1(s,rounding[rnd],mask[rnd]);case 2:return gx_macc_to_output_2(s,rounding[rnd],mask[rnd]);default:return gx_macc_to_output_3(s,rounding[rnd],mask[rnd]);}
}
static inline int64_t gx_dsp_ml(GXDSP *s){switch((s->st1>>7)&3){case 0:return s->macc;case 1:return (int64_t)((uint64_t)s->macc<<2);case 2:return (int64_t)((uint64_t)s->macc<<4);default:return s->macc>>16;}}
static inline void gx_dsp_sync(GXDSP *s){
 if(s->pload||!(s->control&0x10))return;
 s->idle=0;s->pc=s->ca=s->id=0;if(!(s->st0&1)){s->ba0=(s->ba0-1)&255;s->ba1=(s->ba1+1)&255;}s->xba=(s->xba-1)&0x7ffff;s->st1&=~(ST1_MOV|ST1_AOV);s->frames++;
}
int gx_dsp_native_step(GXDSP *);
#endif
