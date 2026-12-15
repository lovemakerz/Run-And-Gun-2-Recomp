#ifndef RG_PCM_MIX_V053_H
#define RG_PCM_MIX_V053_H
/* Experimental wet/dry audio observer, independent of game-visible PCM state. DPCM delta
 * table and nibble ordering: MAME k054539.cpp (BSD-3-Clause), register behavior. */
#include "pcm_progress_v041.h"
#include <math.h>
#include <string.h>
#define RG_REVERB_SIZE 8192u
typedef struct {int32_t reverb[2][RG_REVERB_SIZE];unsigned reverb_pos[2],wet;uint64_t reverb_sent,reverb_returned;double vol[256], pan[15];uint64_t voices8,voices16,voices_dpcm, clipped, dpcm_steps; int32_t dpcm[2][8];} RGMix;
static inline void rg_mix_init(RGMix *m){memset(m,0,sizeof *m);for(unsigned i=0;i<256;i++)m->vol[i]=pow(10.0,-36.0*i/64.0/20.0)/4.0;for(unsigned i=0;i<15;i++)m->pan[i]=sqrt(i/14.0);}
static inline void rg_mix_set_wet(RGMix *m,unsigned enabled){m->wet=!!enabled;memset(m->reverb,0,sizeof m->reverb);memset(m->reverb_pos,0,sizeof m->reverb_pos);}
/* Per-chip mono delay return; registers 04,06,07. Approximation: linear
 * saturated delay line, no feedback, no access through the emulated RAM port. */
static inline void rg_reverb_send(RGMix *m,unsigned chip,const uint8_t *v,int value){
 unsigned vol=(unsigned)v[3]+v[4];if(vol>255)vol=255;
 unsigned delay=((unsigned)v[6]|((unsigned)v[7]<<8))>>3;if(!delay)delay=1;
 unsigned slot=(m->reverb_pos[chip]+delay)&(RG_REVERB_SIZE-1);
 int32_t add=(int32_t)(value*m->vol[vol]*0.5);if(!add)return;
 int32_t sum=m->reverb[chip][slot]+add;m->reverb[chip][slot]=sum>32767?32767:sum< -32768?-32768:sum;m->reverb_sent++;
}
static inline void rg_dpcm_reset(RGMix *m,unsigned chip,unsigned ch){m->dpcm[chip][ch]=0;}
static inline void rg_dpcm_step(RGMix *m,unsigned chip,unsigned ch,uint8_t byte,unsigned parity){
 /* 0 and 8 are zero deltas; the negative codes have descending magnitudes. */
 unsigned code=parity?byte>>4:byte&15u;
 int delta=0;
 if(code && code<8)delta=256*(1<<(code-1));
 else if(code>8)delta=-256*(1<<(15-code));
 int v=m->dpcm[chip][ch]+delta;
 m->dpcm[chip][ch]=v>32767?32767:v< -32768?-32768:v;
 m->dpcm_steps++;
}
static inline int rg_mix_pan(unsigned p){if(p>=0x81&&p<=0x8f)return (int)p-0x81;if(p>=0x11&&p<=0x1f)return (int)p-0x11;return 7;}
static inline int16_t rg_mix_clip(RGMix *m,double x){if(x>32767){m->clipped++;return 32767;}if(x< -32768){m->clipped++;return -32768;}return (int16_t)x;}
static inline void rg_mix_sample(RGMix *m,const PCM *p,const uint8_t *s,size_t n,int16_t out[2]){
 double l=0,r=0;for(unsigned chip=0;chip<2;chip++){const PCM *q=p+chip;if(!(q->reg[0x22f]&1)||!n)continue;if(m->wet){int32_t ret=m->reverb[chip][m->reverb_pos[chip]];m->reverb[chip][m->reverb_pos[chip]]=0;l+=ret;r+=ret;if(ret)m->reverb_returned++;}for(unsigned c=0;c<8;c++){if(!(q->reg[0x22c]&(1u<<c)))continue;const uint8_t *v=q->reg+c*32;unsigned fmt=q->reg[0x200+2*c]&12u;uint32_t pos=pg_le24(v+12);int value=0;
 if(fmt==12)continue;
 if(fmt==8){value=m->dpcm[chip][c];m->voices_dpcm++;}
 else if(pg_end(s,n,fmt,pos))continue;
 else if(fmt==4){unsigned raw=pg_byte(s,n,pos)|(unsigned)pg_byte(s,n,pos+1)<<8;value=raw>=32768?(int)raw-65536:(int)raw;m->voices16++;}
 else {unsigned raw=pg_byte(s,n,pos);value=(raw>=128?(int)raw-256:(int)raw)*256;m->voices8++;}
 int pan=rg_mix_pan(v[5]);double gain=m->vol[v[3]];l+=value*gain*m->pan[pan];r+=value*gain*m->pan[14-pan];if(m->wet)rg_reverb_send(m,chip,v,value);}if(m->wet)m->reverb_pos[chip]=(m->reverb_pos[chip]+1)&(RG_REVERB_SIZE-1);}
 out[0]=rg_mix_clip(m,l);out[1]=rg_mix_clip(m,r);
}
#endif
