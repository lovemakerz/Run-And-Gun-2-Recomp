#ifndef RG_AUDIO_PREFILL_V055_H
#define RG_AUDIO_PREFILL_V055_H
#include <stdint.h>
#define RG_AUDIO_PREFILL 2048u
typedef struct {unsigned running;uint64_t underruns;unsigned threshold;} RGPrefill;
static inline int rg_prefill_ready(RGPrefill *s,unsigned queued,unsigned fill){
 if(s->running && !queued){s->running=0;s->underruns++;}
 return s->running || fill>=(s->threshold?s->threshold:RG_AUDIO_PREFILL);
}
static inline void rg_prefill_submitted(RGPrefill *s){s->running=1;}
#endif
