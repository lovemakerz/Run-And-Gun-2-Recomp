#ifndef RNG_Z80_RUNTIME_H
#define RNG_Z80_RUNTIME_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "sound_link.h"
static SoundLink link;
static uint8_t zr[8],zf,ziff,zim,zram[0x2000],zrom[0x20000],zextra[0x800];
static uint16_t zpc,zsp;
static unsigned zsteps,zunique,zramwrites,zpcmoff;
static uint8_t zvisited[0x8000];
static _Noreturn void zstop(const char *why){unsigned nonzero=0;for(unsigned i=0;i<0x1fc0;i++)nonzero+=zram[i]!=0;printf("Z80_STOP PC=%04x STEPS=%u UNIQUE=%u SP=%04x A=%02x F=%02x IM=%u IFF=%u RAM_WRITES=%u RAM_NONZERO_0_1FBF=%u RESPONSE=%02x REPLIES=%u PCM_KEYOFF=%u REASON=%s\n",zpc,zsteps,zunique,zsp,zr[7],zf,zim,ziff,zramwrites,nonzero,link.response,link.replies,zpcmoff,why);exit(3);}
static inline void ztick(uint16_t p){zpc=p;if(zsteps>=1000000)zstop("step budget");zsteps++;if(p<sizeof zvisited&&!zvisited[p]){zvisited[p]=1;zunique++;}}
static inline uint8_t zread(uint16_t p){uint8_t v;if(p<0x8000)return zrom[p];if(p<0xc000)return zrom[link.bank*0x4000u+p-0x8000u];if(p<0xe000)return zram[p-0xc000];if((p>=0xe230&&p<0xe400)||(p>=0xe630&&p<0xe800))return zextra[p-0xe000];if(p>=0xf000&&p<=0xf003&&sl_z_read(&link,p-0xf000,&v))return v;printf("Z80_UNMODELLED_READ %04x\n",p);zstop("unmodelled Z80 read");}
static inline void zwrite(uint16_t p,uint8_t v){if(p>=0xc000&&p<0xe000){zram[p-0xc000]=v;zramwrites++;return;}if((p>=0xe230&&p<0xe400)||(p>=0xe630&&p<0xe800)){zextra[p-0xe000]=v;return;}if(p==0xf000){sl_z_write(&link,0,v);printf("Z80_REPLY PC=%04x VALUE=%02x\n",zpc,v);return;}if(p==0xf800){sl_control(&link,v);return;}if(p==0xe215||p==0xe615){/* key-off from reset, no channels active; no PCM synthesis */zpcmoff++;printf("Z80_PCM_KEYOFF %04x %02x\n",p,v);return;}printf("Z80_UNMODELLED_WRITE %04x %02x\n",p,v);zstop("unmodelled Z80 write");}
static inline uint16_t zpair(unsigned p){return p==3?zsp:(uint16_t)((zr[p*2]<<8)|zr[p*2+1]);}
static inline void zsetpair(unsigned p,uint16_t v){if(p==3)zsp=v;else{zr[p*2]=v>>8;zr[p*2+1]=(uint8_t)v;}}
static inline void zpush(uint16_t v){zwrite(--zsp,v>>8);zwrite(--zsp,(uint8_t)v);}
static inline uint8_t zget(unsigned r){return r==6?zread(zpair(2)):zr[r];}
static inline void zset(unsigned r,uint8_t v){if(r==6)zwrite(zpair(2),v);else zr[r]=v;}
static inline void zldir_once(void){uint8_t v=zread(zpair(2));zwrite(zpair(1),v);zsetpair(2,zpair(2)+1);zsetpair(1,zpair(1)+1);zsetpair(0,zpair(0)-1);uint8_t t=(uint8_t)(zr[7]+v);zf=(zf&0xc1)|(zpair(0)?4:0)|(t&8)|((t&2)<<4);}
#endif
