/* Host-loading protocol and native DSP state, from inspected TMS57002 behaviour.
   Reference: Olivier Galibert / MAME, BSD-3-Clause.
   No DSP instruction interpreter or fabricated audio output. */
#ifndef GX_TMS57002_LOADER_H
#define GX_TMS57002_LOADER_H
#include <stdint.h>
#include <string.h>
typedef struct GXDSP {
 uint32_t program[256],coeff[256],st0,st1,acc;
 unsigned control,pload,cload,index,phase,pc,ca,host_pending;
 uint64_t bytes,program_words,coeff_words;
 int64_t macc,macc_read,macc_write;
 uint32_t dmem0[256],dmem1[32],si[4],so[4],aacc,creg,xoa,xba,xwr,xrd,txrd,xm_adr;
 uint32_t update[16],host_value;
 unsigned code_variant,repeat,repeat_next;
 uint8_t external[0x40000];
 unsigned id,ba0,ba1,sa,update_head,update_tail,update_active,cval,idle,error,external_phase;
 uint64_t steps,frames,code_revision,code_checked;
 void (*observe)(const struct GXDSP *);
} GXDSP;
static inline void gx_dsp_init(GXDSP *d){memset(d,0,sizeof *d);d->idle=1;d->code_checked=UINT64_MAX;}
static inline void gx_dsp_reset(GXDSP *d){
 d->index=d->pc=d->ca=d->phase=0;d->st0&=~0x3fefu;d->st1&=~0x1f99efu;
 d->host_pending=d->update_head=d->update_tail=d->update_active=d->external_phase=0;
 d->idle=1;d->id=d->ba0=d->ba1=d->xba=d->xoa=d->sa=d->cval=0;
 d->repeat=d->repeat_next=0;
}
static inline void gx_dsp_control(GXDSP *d,unsigned value){
 unsigned pload=!(value&4),cload=!(value&8);
 if(pload&&!d->pload){d->index=d->pc=d->ca=0;d->phase=0;}
 if(cload&&!d->cload)d->index=0;
 d->pload=pload;d->cload=cload;
 if((d->control&0x10)&&!(value&0x10))gx_dsp_reset(d);
 d->control=value;
}
/* Return false on queue overflow, so unsupported traffic cannot be discarded. */
static inline int gx_dsp_byte(GXDSP *d,uint8_t v){
 d->bytes++;
 if(!d->pload&&!d->cload){d->index=0;d->cval=0;return 1;}
 if(!d->pload&&d->cload){
  if(!d->cval){d->sa=v;d->index=0;d->acc=0;d->cval=1;return 1;}
  d->acc=(d->acc<<8)|v;
  if(++d->index==4){unsigned next=(d->update_head+1)&15;if(next==d->update_tail)return 0;d->update[d->update_head]=d->acc;d->update_head=next;d->cval=0;d->index=1;}
  return 1;
 }
 if(!d->index)d->acc=0;
 d->acc=(d->acc<<8)|v;
 unsigned count=d->cload?4:3;
 if(++d->index<count)return 1;
 d->index=0;
 if(d->cload){d->coeff[d->ca]=d->acc;d->ca=(d->ca+1)&255;d->coeff_words++;}
 else if(d->phase==0){d->st0=d->acc&0xffffff;d->phase=1;}
 else if(d->phase==1){d->st1=d->acc&0xffffff;d->phase=2;}
 else{d->program[d->pc]=d->acc&0xffffff;d->pc=(d->pc+1)&255;d->program_words++;d->code_revision++;}
 return 1;
}
static inline unsigned gx_dsp_status(const GXDSP *d){return (d->host_pending?0:4)|(d->pc?2:0)|(d->update_head==d->update_tail?1:0);}
static inline uint8_t gx_dsp_host_read(GXDSP *d){if(!d->host_pending)return 0xff;uint8_t v=(uint8_t)(d->host_value>>(24-8*d->index));if(++d->index==4){d->index=0;d->host_pending=0;}return v;}
#endif
