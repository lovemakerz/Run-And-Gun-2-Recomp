#ifndef RG_PCM_PROGRESS_V041_H
#define RG_PCM_PROGRESS_V041_H
/* Experimental K054539 playback position/status only. No audio mixing.
 * Reference: MAME k054539.cpp (BSD-3-Clause), register map, sample formats
 * and end markers. The old register model is unchanged when disabled. */
#include "pcm_v006.h"
typedef struct { uint32_t last[8]; uint16_t frac[8]; uint8_t seen[8]; uint64_t ticks, ends, loops, bad_format; } PCMProgress;
static inline uint32_t pg_le24(const uint8_t *r){return (uint32_t)r[0]|((uint32_t)r[1]<<8)|((uint32_t)r[2]<<16);}
static inline uint8_t pg_byte(const uint8_t *s,size_t n,uint32_t a){return n?s[(a&0xffffffu)%n]:0;}
static inline int pg_end(const uint8_t *s,size_t n,unsigned fmt,uint32_t p){
 if(fmt==8)return pg_byte(s,n,p>>1)==0x88;
 if(fmt==4)return pg_byte(s,n,p)==0 && pg_byte(s,n,p+1)==0x80;
 return pg_byte(s,n,p)==0x80;
}
static inline void pg_sample(PCM *p,PCMProgress *g,const uint8_t *s,size_t n){
 g->ticks++;
 if(!(p->reg[0x22f]&1)||!p->reg[0x22c]||!n)return;
 for(unsigned ch=0;ch<8;ch++){
  if(!(p->reg[0x22c]&(1u<<ch)))continue;
  uint8_t *r=p->reg+ch*32;const uint8_t *mode=p->reg+0x200+2*ch;
  unsigned fmt=mode[0]&12u; if(fmt==12){g->bad_format++;continue;}
  uint32_t pos=pg_le24(r+12);int32_t frac=(g->seen[ch]&&g->last[ch]==pos)?g->frac[ch]:0;
  int dir=(mode[0]&32)?-1:1;unsigned stride=fmt==4?2:1,mask=0xffffffu;
  if(fmt==8){pos=(pos<<1)|((unsigned)frac>>15);frac=(frac<<1)&65535;mask=0x1ffffffu;}
  frac+=dir*(int32_t)pg_le24(r);
  while(frac<0||frac>=65536){
   frac-=dir*65536;pos=(pos+(uint32_t)(dir*(int)stride))&mask;
   if(pg_end(s,n,fmt,pos)){
    if(mode[1]&1){pos=pg_le24(r+8);if(fmt==8)pos<<=1;g->loops++;}
    if(pg_end(s,n,fmt,pos)){
     if(!(p->reg[0x22f]&128)){p->reg[0x22c]&=(uint8_t)~(1u<<ch);g->ends++;}
     frac=(int32_t)((uint32_t)frac&65535u);break;
    }
   }
  }
  if(fmt==8){frac=(frac>>1)|((pos&1u)<<15);pos>>=1;}
  g->seen[ch]=1;g->last[ch]=pos;g->frac[ch]=(uint16_t)frac;
  if(!(p->reg[0x22f]&128)){r[12]=(uint8_t)pos;r[13]=(uint8_t)(pos>>8);r[14]=(uint8_t)(pos>>16);}
 }
}
/* 48 kHz at 8 MHz estimated Z80 T-states. Exact rational clock. */
static inline unsigned pg_clock(unsigned *phase,unsigned cycles){uint64_t t=(uint64_t)*phase+3u*(uint64_t)cycles;*phase=(unsigned)(t%500u);return (unsigned)(t/500u);}
#endif
