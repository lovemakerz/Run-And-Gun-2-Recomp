#ifndef RNG_Z80_RUNTIME_V052_H
#define RNG_Z80_RUNTIME_V052_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "sound_link.h"
#include "pcm_v006.h"
#include "irq_v007.h"
static AudioTimer timer0;
static unsigned zirq_count,znmi_count;
static uint8_t ziff2,zei_delay,zhalted,zalt_a,zalt_f;
#include <setjmp.h>
static PCM pcm[2];
static void rg_pcm_observe_write(unsigned chip,unsigned r,uint8_t value);
static uint8_t samples[0x400000];
static jmp_buf zescape;
static int zfailed;
static const char *zreason;
static SoundLink link;
static uint8_t zr[8],zf,ziff,zim,zram[0x2000],zrom[0x20000],zextra[0x800];
static uint16_t zpc,zsp,zix,ziy;
static uint8_t zalt_gpr[6];
static inline void zexx(void){for(unsigned i=0;i<6;i++){uint8_t v=zr[i];zr[i]=zalt_gpr[i];zalt_gpr[i]=v;}}
static unsigned long long zsteps,zramwrites;
static unsigned zunique,zpcmoff,zrom_ignored;
static uint8_t zvisited[0x8000];
static _Noreturn void zstop(const char *why){unsigned nonzero=0;for(unsigned i=0;i<0x1fc0;i++)nonzero+=zram[i]!=0;printf("Z80_STOP PC=%04x STEPS=%llu UNIQUE=%u SP=%04x A=%02x F=%02x IM=%u IFF=%u RAM_WRITES=%llu RAM_NONZERO_0_1FBF=%u RESPONSE=%02x REPLIES=%u PCM_KEYOFF=%u REASON=%s\n",zpc,zsteps,zunique,zsp,zr[7],zf,zim,ziff,zramwrites,nonzero,link.response,link.replies,zpcmoff,why);zfailed=1;zreason=why;longjmp(zescape,1);}
static inline void ztick(uint16_t p){zpc=p;if(zsteps>=(interactive_session?UINT64_MAX:(input_multi_period?2500000001ull:650000001u)))zstop("step budget");zsteps++;if(p<sizeof zvisited&&!zvisited[p]){zvisited[p]=1;zunique++;}}
static inline uint8_t zread(uint16_t p){uint8_t v;if(p<0x8000)return zrom[p];if(p<0xc000)return zrom[link.bank*0x4000u+p-0x8000u];if(p<0xe000)return zram[p-0xc000];if((p>=0xe230&&p<0xe400)||(p>=0xe630&&p<0xe800))return zextra[p-0xe000];if((p>=0xe000&&p<=0xe22f)||(p>=0xe400&&p<=0xe62f)){if(pcm_read(&pcm[(p-0xe000)/0x400],(p-0xe000)%0x400,samples,sizeof samples,&v))return v;zstop("PCM sample outside ROM");}if(p>=0xf000&&p<=0xf003&&sl_z_read(&link,p-0xf000,&v))return v;printf("Z80_UNMODELLED_READ %04x\n",p);zstop("unmodelled Z80 read");}
static inline void zwrite(uint16_t p,uint8_t v){if(p<0xc000){zrom_ignored++;if(zrom_ignored<=16)printf("Z80_ROM_WRITE_IGNORED PC=%04x ADDR=%04x VALUE=%02x IX=%04x SP=%04x\n",zpc,p,v,zix,zsp);return;}if(p>=0xc000&&p<0xe000){zram[p-0xc000]=v;zramwrites++;return;}if((p>=0xe230&&p<0xe400)||(p>=0xe630&&p<0xe800)){zextra[p-0xe000]=v;return;}if(p==0xf000){uint8_t old=link.response;sl_z_write(&link,0,v);if(link.replies<=16||old!=v)printf("Z80_REPLY PC=%04x VALUE=%02x\n",zpc,v);return;}if(p==0xf800){sl_control(&link,v);at_gate(&timer0,v&16);return;}if((p>=0xe000&&p<=0xe22f)||(p>=0xe400&&p<=0xe62f)){unsigned r=(p-0xe000)%0x400;rg_pcm_observe_write((p-0xe000)/0x400,r,v);pcm_write(&pcm[(p-0xe000)/0x400],r,v);if(r==0x215)zpcmoff++;if(p<0xe400){if(r==0x227)at_frequency(&timer0,v);if(r==0x22f)at_enable(&timer0,v&32);}return;}if(p>=0xfff0&&p<=0xfff3)return;printf("Z80_UNMODELLED_WRITE %04x %02x\n",p,v);zstop("unmodelled Z80 write");}
static inline uint16_t zpair(unsigned p){return p==3?zsp:(uint16_t)((zr[p*2]<<8)|zr[p*2+1]);}
static inline void zsetpair(unsigned p,uint16_t v){if(p==3)zsp=v;else{zr[p*2]=v>>8;zr[p*2+1]=(uint8_t)v;}}
static inline void zpush(uint16_t v){zwrite(--zsp,v>>8);zwrite(--zsp,(uint8_t)v);}
static inline uint8_t zget(unsigned r){return r==6?zread(zpair(2)):zr[r];}
static inline void zset(unsigned r,uint8_t v){if(r==6)zwrite(zpair(2),v);else zr[r]=v;}
static inline void zldir_once(void){uint8_t v=zread(zpair(2));zwrite(zpair(1),v);zsetpair(2,zpair(2)+1);zsetpair(1,zpair(1)+1);zsetpair(0,zpair(0)-1);uint8_t t=(uint8_t)(zr[7]+v);zf=(zf&0xc1)|(zpair(0)?4:0)|(t&8)|((t&2)<<4);}
static inline unsigned zpar(uint8_t v){v^=v>>4;v^=v>>2;v^=v>>1;return !(v&1);}
static inline uint8_t zsz(uint8_t v){return (v&0xa8)|(v?0:0x40);}
static inline void zlogic(uint8_t v,unsigned kind){if(kind==0)zr[7]&=v;else if(kind==1)zr[7]^=v;else zr[7]|=v;zf=zsz(zr[7])|(zpar(zr[7])?4:0)|(kind==0?16:0);}
static inline uint8_t zaddsub(uint8_t x,uint8_t y,unsigned sub,unsigned carry){unsigned n=sub?(unsigned)x-y-carry:(unsigned)x+y+carry;uint8_t v=n;zf=zsz(v)|((x^y^v)&16)|((sub?((x^y)&(x^v)):((~(x^y))&(x^v)))&128?4:0)|(sub?2:0)|((n&256)?1:0);return v;}
static inline void zincdec(unsigned r,unsigned sub){uint8_t v=zget(r),oldc=zf&1;uint8_t res=zaddsub(v,1,sub,0);zf=(zf&~1u)|oldc;zset(r,res);}
static inline void zsbc16(unsigned p){unsigned x=zpair(2),y=zpair(p),n=x-y-(zf&1);uint16_t v=n;zf=((v>>8)&0xa8)|(v?0:64)|(((x^y^v)&0x1000)?16:0)|(((x^y)&(x^v)&0x8000)?4:0)|2|((n&0x10000)?1:0);zsetpair(2,v);}
static inline void zadd16(unsigned p){unsigned x=zpair(2),y=zpair(p),n=x+y;zf=(zf&0xc4)|((n>>8)&0x28)|(((x^y^n)&0x1000)?16:0)|((n>>16)&1);zsetpair(2,n);}
static inline int zcond(unsigned c){static const uint8_t mask[]={64,64,1,1,4,4,128,128};return !!(zf&mask[c])==(int)(c&1);}
static inline uint16_t zpop(void){uint16_t v=zread(zsp++);return v|((uint16_t)zread(zsp++)<<8);}
static inline int zinterrupt(void){
 if(timer0.pending){timer0.pending=0;zhalted=0;ziff=0;zpush(zpc);zpc=0x66;znmi_count++;return 1;}
 if(link.irq_pending&&ziff&&!zei_delay){if(zim!=1)zstop("unsupported interrupt mode");link.irq_pending=0;zhalted=0;ziff=ziff2=0;zpush(zpc);zpc=0x38;zirq_count++;return 1;}return 0;
}
#endif
