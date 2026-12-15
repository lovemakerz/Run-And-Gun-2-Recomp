/* GX 93C46 x16 serial EEPROM. 1 start + 2 opcode + 6 address bits.
   Development copy in RAM only; no access to the user's existing save files.
   Busy duration is explicit scheduler policy, not hardware-accurate timing. */
#ifndef GX_EEPROM93C46_H
#define GX_EEPROM93C46_H
#include <stdint.h>
#include <string.h>
typedef struct {
 uint16_t words[64],data;
 unsigned cs,clk,phase,bits,command,address,out,enabled,pending,busy;
 uint64_t commands,reads,writes,blocked;
} GX93C46;
static inline void gx_ee_init(GX93C46 *e){memset(e,0,sizeof *e);for(unsigned i=0;i<64;i++)e->words[i]=0xffff;e->out=1;}
static inline void gx_ee_clock(GX93C46 *e){if(e->busy&&!--e->busy)e->out=1;}
static inline void gx_ee_commit(GX93C46 *e){
 if(!e->pending)return;
 if(!e->enabled){e->blocked++;e->pending=0;return;}
 if(e->pending==1)e->words[e->address]=e->data;
 else if(e->pending==2)e->words[e->address]=0xffff;
 else if(e->pending==3)for(unsigned i=0;i<64;i++)e->words[i]=0xffff;
 else if(e->pending==4)for(unsigned i=0;i<64;i++)e->words[i]&=e->data;
 e->writes++;e->busy=24000;e->pending=0;
}
static inline void gx_ee_pins(GX93C46 *e,unsigned v){
 unsigned cs=(v>>1)&1,clk=(v>>2)&1,di=v&1;
 if(!cs){if(e->cs)gx_ee_commit(e);e->cs=0;e->clk=clk;e->phase=e->bits=e->command=0;e->out=1;return;}
 if(!e->cs){e->phase=e->bits=e->command=0;e->out=e->busy?0:1;}
 unsigned rising=cs&&e->cs&&clk&&!e->clk;e->cs=cs;e->clk=clk;
 if(!rising||e->busy)return;
 if(e->phase==0){if(di){e->phase=1;e->bits=e->command=0;}return;}
 if(e->phase==1){
  e->command=(e->command<<1)|di;if(++e->bits<8)return;
  e->commands++;unsigned op=e->command>>6;e->address=e->command&63;e->bits=0;
  if(op==2){e->phase=2;e->out=0;e->reads++;}
  else if(op==1){e->phase=3;e->data=0;}
  else if(op==3){e->pending=2;e->phase=4;}
  else{unsigned special=e->address>>4;e->phase=4;if(special==0)e->enabled=0;else if(special==3)e->enabled=1;else if(special==2)e->pending=3;else{e->phase=5;e->data=0;}}
  return;
 }
 if(e->phase==2){e->out=(e->words[e->address]>>(15-e->bits))&1;if(++e->bits==16){e->bits=0;e->address=(e->address+1)&63;}return;}
 if(e->phase==3||e->phase==5){e->data=(uint16_t)((e->data<<1)|di);if(++e->bits==16){e->pending=e->phase==3?1:4;e->phase=4;}}
}
static inline unsigned gx_ee_do(const GX93C46 *e){return e->cs?(e->busy?0:e->out):1;}
#endif
