#ifndef RNG_PCM_V006_H
#define RNG_PCM_V006_H
#include <stdint.h>
#include <stddef.h>
typedef struct { uint8_t reg[0x230], pos[8][3], reverb[0x8000]; uint32_t ptr; unsigned writes, reads, keyoff, keyon; } PCM;
/* Register model only: no synthesis, timer advancement, or channel position advancement. */
static inline void pcm_write(PCM *p,unsigned r,uint8_t v){
 if(r<0x100 && (p->reg[0x22f]&1) && (r&31)>=12 && (r&31)<=14){p->pos[r>>5][(r&31)-12]=v;p->writes++;return;}
 if(r==0x214){p->keyon++;for(unsigned c=0;c<8;c++)if(v&(1u<<c)){if(p->reg[0x22f]&1)for(unsigned j=0;j<3;j++)p->reg[c*32+12+j]=p->pos[c][j];if(!(p->reg[0x22f]&128))p->reg[0x22c]|=1u<<c;}}
 if(r==0x215){p->keyoff++;if(!(p->reg[0x22f]&128))p->reg[0x22c]&=(uint8_t)~v;}
 if(r==0x22e)p->ptr=0;
 if(r==0x22d){if(p->reg[0x22e]==0x80)p->reverb[(p->ptr&0x3fff)|((p->ptr&0x10000)>>2)]=v;p->ptr=(p->ptr+1)&0x1ffff;}
 p->reg[r]=v;p->writes++;
}
static inline int pcm_read(PCM *p,unsigned r,const uint8_t *samples,size_t size,uint8_t *v){
 if(r==0x22d){if(!(p->reg[0x22f]&16)){*v=0;return 1;}unsigned a=(unsigned)p->reg[0x22e]*0x20000u+p->ptr;
 if(p->reg[0x22e]==0x80)*v=p->reverb[(p->ptr&0x3fff)|((p->ptr&0x10000)>>2)];else if(a<size)*v=samples[a];else return 0;
 p->ptr=(p->ptr+1)&0x1ffff;
 }else *v=p->reg[r];p->reads++;return 1;
}
#endif
