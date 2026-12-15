#ifndef RG_PCM_PROGRESS_V053_H
#define RG_PCM_PROGRESS_V053_H
#include "pcm_mix_v053.h"
/* Same game-visible progression as V041, plus observer of traversed nibbles. */
static inline void pg_sample_v052(PCM *p,PCMProgress *g,const uint8_t *s,size_t n,RGMix *mix,unsigned chip){
 g->ticks++;
 if(!(p->reg[0x22f]&1)||!p->reg[0x22c]||!n)return;
 for(unsigned ch=0;ch<8;ch++){
  if(!(p->reg[0x22c]&(1u<<ch)))continue;
  uint8_t *r=p->reg+ch*32;const uint8_t *mode=p->reg+0x200+2*ch;
  unsigned fmt=mode[0]&12u; if(fmt==12){g->bad_format++;continue;}
  uint32_t pos=pg_le24(r+12);int32_t frac=(g->seen[ch]&&g->last[ch]==pos)?g->frac[ch]:0;
  if(mix && (!g->seen[ch]||g->last[ch]!=pos||fmt!=8))rg_dpcm_reset(mix,chip,ch);
  int dir=(mode[0]&32)?-1:1;unsigned stride=fmt==4?2:1,mask=0xffffffu;
  if(fmt==8){pos=(pos<<1)|((unsigned)frac>>15);frac=(frac<<1)&65535;mask=0x1ffffffu;}
  frac+=dir*(int32_t)pg_le24(r);
  while(frac<0||frac>=65536){
   frac-=dir*65536;pos=(pos+(uint32_t)(dir*(int)stride))&mask;
   if(pg_end(s,n,fmt,pos)){
    if(mode[1]&1){pos=pg_le24(r+8);if(fmt==8)pos<<=1;g->loops++;}
    if(pg_end(s,n,fmt,pos)){
     if(!(p->reg[0x22f]&128)){p->reg[0x22c]&=(uint8_t)~(1u<<ch);g->ends++;}
     if(mix&&fmt==8)rg_dpcm_reset(mix,chip,ch);
     frac=(int32_t)((uint32_t)frac&65535u);break;
    }
   }
   if(mix&&fmt==8)rg_dpcm_step(mix,chip,ch,pg_byte(s,n,pos>>1),pos&1u);
  }
  if(fmt==8){frac=(frac>>1)|((pos&1u)<<15);pos>>=1;}
  g->seen[ch]=1;g->last[ch]=pos;g->frac[ch]=(uint16_t)frac;
  if(!(p->reg[0x22f]&128)){r[12]=(uint8_t)pos;r[13]=(uint8_t)(pos>>8);r[14]=(uint8_t)(pos>>16);}
 }
}
#endif
