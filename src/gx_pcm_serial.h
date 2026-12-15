/* GX adaptation of the frozen V104 PCM progression and mixing helpers.
   K054539 reference: Olivier Galibert, MAME 0.289, BSD-3-Clause.
   Reuses V104 register access, ROM helpers, volume/pan and DPCM delta code.
   GX keeps each chip stereo, retained voice values and chip RAM reverb;
   the V104 approximate, combined observer is not used as a GX sound device. */
#ifndef GX_PCM_SERIAL_H
#define GX_PCM_SERIAL_H
#include "../v104/pcm_mix_v053.h"
#include "tms57002_loader.h"

typedef struct {uint32_t pos;int32_t frac,value,previous;} GXPCMVoice;
typedef struct {
 GXPCMVoice voice[2][8];
 RGMix tables;
 unsigned reverb_pos[2];
 uint64_t frames,active_frames,nonzero_inputs,ends,loops,steps8,steps16,steps_dpcm;
 unsigned error;
} GXPCMSerial;
static inline void gx_pcm_serial_init(GXPCMSerial *s){memset(s,0,sizeof *s);rg_mix_init(&s->tables);for(unsigned i=0;i<15;i++)s->tables.pan[i]=sqrt((double)i)/sqrt(14.0);}
static inline int gx_pcm_ram_read(const PCM *p,unsigned word){unsigned a=(word&0x3fff)*2;unsigned v=p->reverb[a]|((unsigned)p->reverb[a+1]<<8);return v>=32768?(int)v-65536:(int)v;}
static inline void gx_pcm_ram_write(PCM *p,unsigned word,int value){unsigned a=(word&0x3fff)*2;uint16_t v=(uint16_t)value;p->reverb[a]=(uint8_t)v;p->reverb[a+1]=(uint8_t)(v>>8);}
/* A reference sound_stream put_int truncates the accumulated value to int32
   before normalizing it. No int16 clipping occurs between a chip and DSP. */
static inline int gx_pcm_serial_chip(GXPCMSerial *s,PCM *p,unsigned chip,const uint8_t *rom,size_t size,float out[2]){
 out[0]=out[1]=0;
 if(!(p->reg[0x22f]&1))return 1;
 if(!size||chip>1)return 0;
 unsigned rp=s->reverb_pos[chip];double l=gx_pcm_ram_read(p,rp),r=l;gx_pcm_ram_write(p,rp,0);
 if(p->reg[0x22c])s->active_frames++;
 for(unsigned ch=0;ch<8;ch++){
  if(!(p->reg[0x22c]&(1u<<ch)))continue;
  uint8_t *v=p->reg+ch*32;const uint8_t *mode=p->reg+0x200+ch*2;
  unsigned fmt=mode[0]&12u;if(fmt==12){s->error=1;return 0;}
  GXPCMVoice *q=&s->voice[chip][ch];uint32_t pos=pg_le24(v+12);
  int32_t frac=0,value=0,previous=0;if(pos==q->pos){frac=q->frac;value=q->value;previous=q->previous;}
  int dir=mode[0]&32?-1:1;unsigned stride=fmt==4?2:1;
  if(fmt==8){pos=(pos<<1)|(((unsigned)frac>>15)&1);frac=(int32_t)((uint32_t)frac<<1)&65535;}
  frac+=dir*(int32_t)pg_le24(v);
  while(frac<0||frac>=65536){
   frac-=dir*65536;pos=(pos+(uint32_t)(dir*(int)stride));previous=value;
   if(pg_end(rom,size,fmt,pos)){
    if(mode[1]&1){pos=pg_le24(v+8);if(fmt==8)pos<<=1;s->loops++;}
    if(pg_end(rom,size,fmt,pos)){
     if(!(p->reg[0x22f]&128))p->reg[0x22c]&=(uint8_t)~(1u<<ch);
     value=0;s->ends++;break;
    }
   }
   if(fmt==8){s->tables.dpcm[chip][ch]=previous;rg_dpcm_step(&s->tables,chip,ch,pg_byte(rom,size,pos>>1),pos&1);value=s->tables.dpcm[chip][ch];s->steps_dpcm++;}
   else if(fmt==4){unsigned raw=pg_byte(rom,size,pos)|((unsigned)pg_byte(rom,size,pos+1)<<8);value=raw>=32768?(int)raw-65536:(int)raw;s->steps16++;}
   else{unsigned raw=pg_byte(rom,size,pos);value=(raw>=128?(int)raw-256:(int)raw)*256;s->steps8++;}
  }
  if(fmt==8){frac>>=1;frac|=(int32_t)((pos&1)<<15);pos>>=1;}
  int pan=rg_mix_pan(v[5]);double gain=s->tables.vol[v[3]];
  l+=value*gain*s->tables.pan[pan];r+=value*gain*s->tables.pan[14-pan];
  unsigned rv=(unsigned)v[3]+v[4];if(rv>255)rv=255;
  /* The reference adds the playback cursor twice and wraps the send to
     8192 words. Preserve this reference behavior, not a physical PCB claim. */
  unsigned delay=((unsigned)v[6]|((unsigned)v[7]<<8))>>3;
  unsigned dest=(delay+2*rp)&0x1fff;
  gx_pcm_ram_write(p,dest,gx_pcm_ram_read(p,dest)+(int16_t)(value*s->tables.vol[rv]*0.5));
  q->pos=pos;q->frac=frac;q->value=value;q->previous=previous;
  if(!(p->reg[0x22f]&128)){v[12]=(uint8_t)pos;v[13]=(uint8_t)(pos>>8);v[14]=(uint8_t)(pos>>16);}
 }
 s->reverb_pos[chip]=(rp+1)&0x1fff;
 out[0]=(float)((int32_t)l/32768.0);out[1]=(float)((int32_t)r/32768.0);return 1;
}
static inline uint32_t gx_pcm_to_dsp(float normalized,unsigned st0){float routed=normalized*0.5f;float scale=(st0&8)?8388608.0f:32768.0f;return (uint32_t)(int32_t)(routed*scale)&0xffffff;}
static inline int gx_pcm_serial_frame(GXPCMSerial *s,PCM p[2],const uint8_t *rom,size_t size,GXDSP *d,float dry[4]){
 for(unsigned chip=0;chip<2;chip++)if(!gx_pcm_serial_chip(s,&p[chip],chip,rom,size,&dry[chip*2]))return 0;
 for(unsigned i=0;i<4;i++){d->si[i]=gx_pcm_to_dsp(dry[i],d->st0);if(d->si[i])s->nonzero_inputs++;}
 s->frames++;return 1;
}
/* Dry speakers plus preceding DSP outputs, as in the reference stream graph.
   This is a diagnostic sample, not a Windows playback backend. */
static inline void gx_pcm_speaker(const float dry[4],const GXDSP *d,float out[2]){
 out[0]=dry[0]+dry[2];out[1]=dry[1]+dry[3];
 for(unsigned i=0;i<4;i++){int32_t value=(int32_t)(d->so[i]<<8);out[i&1]+=(float)(value/2147483648.0)*0.3f;}
}
#endif
