#ifndef RNG_IRQ_V007_H
#define RNG_IRQ_V007_H
#include <stdint.h>
/* Integer phase accumulator, units: Z80 T-states at 8 MHz. PCM clock 18.432 MHz.
 * Half-period = 1/(2*(38+value)*10/3 Hz). Only chip 0 is wired to NMI. */
typedef struct { uint64_t phase; uint8_t value,configured,enabled,level,line,pending,gate; unsigned rises,edges; } AudioTimer;
static inline void at_gate(AudioTimer *t, unsigned enabled){t->gate=!!enabled;if(!t->gate)t->line=0;}
static inline void at_frequency(AudioTimer *t,uint8_t v){t->value=v;t->configured=1;t->phase=0;t->level=0;}
static inline void at_enable(AudioTimer *t,unsigned enabled){t->enabled=!!enabled;if(!t->enabled)t->level=0;}
static inline void at_advance(AudioTimer *t,unsigned cycles){if(!t->configured)return;t->phase+=(uint64_t)cycles*20*(38u+t->value);while(t->phase>=24000000u){t->phase-=24000000u;if(t->enabled){t->level^=1;t->edges++;if(t->level){t->rises++;if(t->gate&&!t->line){t->line=1;t->pending=1;}}}}}
#endif
