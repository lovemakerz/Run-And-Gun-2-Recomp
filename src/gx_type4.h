/* CPU-facing GX type4 command strobe. Data movement follows inspected MAME
   0.289 konamigx.cpp; R. Belmont, Acho A. Tang and contributors, BSD-3-Clause.
   Only verified Run and Gun 2 commands are accepted. No success bypass. */
#ifndef GX_TYPE4_H
#define GX_TYPE4_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
typedef struct {int32_t opcode;unsigned clock,param;uint64_t writes,falling_edges,commands,ram_copies,sprite_words,reference_noops;} GXType4;
static inline void gx_type4_init(GXType4 *s){memset(s,0,sizeof *s);s->opcode=-1;}
/* Return 1 on modelled command, 2 on explicit MAME-unimplemented command,
   0 on idle strobe, -1 unknown, -2 bad range. */
static inline int gx_type4_write(GXType4 *s,unsigned offset,uint32_t data,uint8_t *ram,size_t ram_size,uint8_t *sprites,size_t sprite_size){
 s->writes++;
 if(offset==1){s->opcode=(int32_t)(data>>16);return 0;}
 if(offset!=0)return -2;
 if(!(data&0xff00))s->param=data&0xffff;
 unsigned clock=(data>>16)&0x200;
 if(!clock&&s->clock){
  s->falling_edges++;
  if(s->opcode>=0){
   unsigned reference_noop=0;
   switch(s->opcode){
   case 0x0a56:
    if(ram_size<0x1800)return -2;
    memcpy(ram+0x1400,ram+0x1000,0x400);s->ram_copies++;break;
   case 0x0b16:
    if(ram_size<0x1400||sprite_size<0x200)return -2;
    for(unsigned i=0;i<0x100;i++){sprites[2*i]=ram[0x1000+4*i];sprites[2*i+1]=ram[0x1001+4*i];}s->sprite_words+=0x100;break;
   case 0x3a4f:
    if(ram_size<0x19400||sprite_size<0x1800)return -2;
    for(unsigned i=0;i<0x400;i++){sprites[0x1000+2*i]=ram[0x18400+4*i];sprites[0x1001+2*i]=ram[0x18401+4*i];}s->sprite_words+=0x400;break;
   /* Actual opcode constants in the game's 0x209962 command chain.
      MAME 0.289 implements no data movement for these. This reproduces that
      incomplete reference behaviour; it does not claim their FPGA semantics. */
   case 0x1b5c:case 0x335e:case 0x125c:case 0x3a56:
   case 0x1b55:case 0x3357:case 0x1255:
    reference_noop=1;s->reference_noops++;break;
   default:return -1;
   }
   s->commands++;s->opcode=-1;s->clock=clock;return reference_noop?2:1;
  }
 }
 s->clock=clock;return 0;
}
#endif
