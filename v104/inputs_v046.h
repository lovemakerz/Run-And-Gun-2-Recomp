#ifndef INPUTS_V046_H
#define INPUTS_V046_H
#include <stdint.h>
/* Active-low input bytes; high/low lane order from rungun_state::sysregs_r. */
static unsigned input_continue,input_multi_period,input_final_period;
static unsigned input_demo,input_late,input_isolated,input_isolated_mask;
static unsigned input_reads[5],input_active_reads[5];
static inline unsigned input_mask(unsigned frame,unsigned begin,unsigned end,unsigned mask){return frame>=begin&&frame<end?mask:0;}
static inline uint8_t input_value(unsigned index,unsigned frame,unsigned enabled){
 unsigned mask=0;
 if(enabled){
  if(index==4)mask=input_mask(frame,2205,2220,1)|input_mask(frame,2240,2255,1);
  if(index==1)mask=input_mask(frame,2270,2285,0x80)|input_mask(frame,2350,2365,0x80)|input_mask(frame,2420,2435,0x10)|input_mask(frame,2500,2515,0x10)|input_mask(frame,2580,2595,0x02)|input_mask(frame,2660,2675,0x10);
 }
 return (uint8_t)~mask;
}
static inline uint8_t input_read(unsigned index,unsigned frame){uint8_t v=input_value(index,frame,input_demo);if(input_demo&&input_late&&index==1){unsigned mask=input_mask(frame,4200,4240,0x02)|input_mask(frame,4280,4320,0x01)|input_mask(frame,4360,4400,0x04)|input_mask(frame,4440,4480,0x08)|input_mask(frame,4520,4535,0x10)|input_mask(frame,4560,4575,0x20)|input_mask(frame,4600,4615,0x40);v&=(uint8_t)~mask;}if(input_demo&&input_isolated&&index==1){v&=(uint8_t)~input_mask(frame,4500,4540,input_isolated_mask);}if(input_demo&&input_late&&input_continue){unsigned mask=0;if(index==4)mask=input_mask(frame,13800,13815,1)|input_mask(frame,13840,13855,1);if(index==1)mask=input_mask(frame,13880,13895,0x80)|input_mask(frame,13940,13955,0x80);v&=(uint8_t)~mask;}if(input_demo&&input_late&&input_continue&&input_multi_period){unsigned mask=0; /* Preload credits during Q2; periodic Start attempts near its expected end. */
 if(index==4)for(unsigned f=18000;f<18160;f+=40)mask|=input_mask(frame,f,f+15,1);
 if(index==1&&frame>=24000&&frame<31000&&(frame-24000)%180<15)mask|=0x80;
 v&=(uint8_t)~mask;}
 /* Optional Q3 continuation: actual coin/start input, no RAM modifications. */
 if(input_demo&&input_late&&input_continue&&input_multi_period&&input_final_period){
  unsigned mask=0;
  if(index==4)for(unsigned f=38440;f<38600;f+=40)mask|=input_mask(frame,f,f+15,1);
  if(index==1&&frame>=38820&&frame<39800&&(frame-38820)%60<15)mask|=0x80;
  v&=(uint8_t)~mask;
 }
 input_reads[index]++;if(v!=255)input_active_reads[index]++;return v;}
#endif
