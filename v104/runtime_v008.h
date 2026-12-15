/* Partial board memory model; no timing, sound or graphics; experimental read-only EEPROM. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "eeprom.h"
#include "z80_runtime_v008.h"
static void zstep(void);
static unsigned main_sound_reads,main_sound_writes;
static unsigned last_sound_read=256;
static int audio_boundary;
static void audio_tick(void){if(zfailed)return;if(setjmp(zescape)==0){at_advance(&timer0,4);if(zinterrupt())return;if(!zhalted){zstep();if(zei_delay)zei_delay--;}}}
static int read_exact(const char *p,void *buf,size_t size){FILE *f=fopen(p,"rb");if(!f)return 0;size_t n=fread(buf,1,size,f);int c=fgetc(f);fclose(f);return n==size&&c==EOF;}
static int load_audio(const char *z,const char *s){return read_exact(z,zrom,sizeof zrom)&&read_exact(s,samples,sizeof samples);}
static Eeprom eeprom;
static unsigned dsw_reads;
static unsigned ee_check_seen;
static uint32_t d[8],a[8],sr=0x2700,pc,steps,writes,reads,ramwrites,devicewrites,unique;
static unsigned char visited[0x300000/2];
static unsigned char rom[0x300000],ram[0x20000],sys[32],ccu[32],sprite[2][0x2000],ttl[2][0x2000],palette[2][0x800],roz[2][0x10000],line[0x800],objreg[16],objctrl[8],rozctrl[32],sound[32];
static unsigned bank, unknown_sound_zero;
static unsigned count_nonzero(const unsigned char *p,size_t n){unsigned c=0;for(size_t i=0;i<n;i++)c+=p[i]!=0;return c;}
static uint32_t mask(unsigned n){return n==4?UINT32_MAX:(1u<<(8*n))-1u;}
static void nz(uint32_t v,unsigned n){v&=mask(n);sr=(sr&~15u)|(v==0?4u:0u)|(v&(1u<<(8*n-1))?8u:0u);}
/* ALU flags: X N Z V C, CMP preserves X. */
static inline uint32_t alu_sub(uint32_t x,uint32_t y,unsigned n,int extend){uint32_t m=mask(n),sign=1u<<(8*n-1);x&=m;y&=m;uint32_t r=(x-y)&m;unsigned c=y>x,v=!!((x^y)&(x^r)&sign);nz(r,n);sr|=c|(v<<1);if(extend)sr=(sr&~16u)|(c<<4);return r;}
static inline uint32_t alu_add(uint32_t x,uint32_t y,unsigned n){uint32_t m=mask(n),sign=1u<<(8*n-1);x&=m;y&=m;uint64_t sum=(uint64_t)x+y;uint32_t r=(uint32_t)sum&m;unsigned c=sum>m,v=!!(~(x^y)&(x^r)&sign);nz(r,n);sr=(sr&~16u)|c|(v<<1)|(c<<4);return r;}
static inline uint32_t shift_op(uint32_t x,unsigned n,unsigned count,unsigned kind,int left){uint32_t m=mask(n),sign=1u<<(8*n-1);x&=m;unsigned c=0,v=0,ex=!!(sr&16);for(unsigned i=0;i<count;i++){unsigned oldsign=!!(x&sign);c=left?oldsign:(x&1);unsigned in=kind==3?c:kind==2?ex:(!left&&kind==0?oldsign:0);x=left?((x<<1)|in)&m:(x>>1)|(in?sign:0);if(kind==0&&left&&oldsign!=!!(x&sign))v=1;if(kind!=3)ex=c;}nz(x,n);if(!count&&kind==2)c=ex;sr=(sr&~16u)|(ex<<4)|c|(v<<1);return x;}
static int cond(unsigned c){unsigned n=!!(sr&8),z=!!(sr&4),v=!!(sr&2),k=!!(sr&1); switch(c){case 2:return !k&&!z;case 3:return k||z;case 4:return !k;case 5:return k;case 6:return !z;case 7:return z;case 8:return !v;case 9:return v;case 10:return !n;case 11:return n;case 12:return n==v;case 13:return n!=v;case 14:return !z&&n==v;case 15:return z||n!=v;default:return c==0;}}
static _Noreturn void stop(const char *reason){printf("STOP PC=%06x STEPS=%u WRITES=%u READS=%u RAM_WRITES=%u DEVICE_WRITES=%u UNIQUE=%u D0=%08x SR=%04x A0=%08x SP=%08x REASON=%s\n",pc,steps,writes,reads,ramwrites,devicewrites,unique,d[0],sr,a[0],a[7],reason);printf("EEPROM commands=%u reads=%u DSW_reads=%u\n",eeprom.commands,eeprom.reads,dsw_reads);printf("SYNC main_reads=%u main_writes=%u irq_requests=%u z80_steps=%u z80_stalled=%d response=%02x reason=%s\n",main_sound_reads,main_sound_writes,link.requests,zsteps,zfailed,link.response,zreason?zreason:"none");printf("PCM writes=%u/%u reads=%u/%u keyoff=%u/%u timer=%02x/%02x control=%02x/%02x\n",pcm[0].writes,pcm[1].writes,pcm[0].reads,pcm[1].reads,pcm[0].keyoff,pcm[1].keyoff,pcm[0].reg[0x227],pcm[1].reg[0x227],pcm[0].reg[0x22f],pcm[1].reg[0x22f]);printf("IRQ delivered=%u NMI=%u timer_edges=%u timer_rises=%u pending=%u gate=%u\n",zirq_count,znmi_count,timer0.edges,timer0.rises,link.irq_pending,timer0.gate);printf("VIDEO bank=%u nonzero_bytes palette=%u/%u sprite=%u/%u ttl=%u/%u roz=%u/%u line=%u unknown_sound_zero=%u\n",bank,count_nonzero(palette[0],sizeof palette[0]),count_nonzero(palette[1],sizeof palette[1]),count_nonzero(sprite[0],sizeof sprite[0]),count_nonzero(sprite[1],sizeof sprite[1]),count_nonzero(ttl[0],sizeof ttl[0]),count_nonzero(ttl[1],sizeof ttl[1]),count_nonzero(roz[0],sizeof roz[0]),count_nonzero(roz[1],sizeof roz[1]),count_nonzero(line,sizeof line),unknown_sound_zero);exit(3);}
static void tick(uint32_t p){pc=p;if(audio_boundary)stop("audio observation boundary: Z80 stalled");if((steps&1)==0)audio_tick();if(steps>=100000000u)stop("step budget");steps++;int first=p<sizeof rom && !visited[p/2];if(first){visited[p/2]=1;unique++;}if(p==0x25884&&!ee_check_seen++){printf("EEPROM_DIAGNOSTIC D0=%08x D5=%08x A3=%08x\n",d[0],d[5],a[3]);}if(first&&(p==0x772||p==0x259f2))printf("CHECKPOINT PC=%06x STEPS_BEFORE=%u D0=%08x SR=%04x A0=%08x SP=%08x WRITES=%u\n",p,steps-1,d[0],sr,a[0],a[7],writes);}
static int load_rom(const char *p){FILE *f=fopen(p,"rb"); if(!f)return 0;size_t n=fread(rom,1,sizeof rom,f);int extra=fgetc(f);fclose(f);return n==sizeof rom && extra==EOF;}
static unsigned char *region(uint32_t x,int wr){
 if(x<sizeof rom && !wr)return rom+x;
 if(x>=0x380000&&x<0x3a0000)return ram+(x-0x380000);
 if(x>=0x480000&&x<0x480020)return sys+(x-0x480000);
 if(x>=0x4c0000&&x<0x4c0020&&wr)return ccu+(x-0x4c0000);
 if(x>=0x300000&&x<0x300800)return palette[bank^1]+(x-0x300000);
 if(x>=0x600000&&x<0x602000)return sprite[bank]+(x-0x600000);
 if(x>=0x740000&&x<0x742000)return ttl[bank^1]+(x-0x740000);
 if(x>=0x6c0000&&x<0x6d0000)return roz[bank^1]+(x-0x6c0000);
 if(x>=0x700000&&x<0x700800)return line+(x-0x700000);
 if(wr&&x>=0x5c0010&&x<0x5c0020)return objreg+(x-0x5c0010);
 if(wr&&x>=0x640000&&x<0x640008)return objctrl+(x-0x640000);
 if(wr&&x>=0x680000&&x<0x680020)return rozctrl+(x-0x680000);
 if(wr&&x>=0x580000&&x<0x580020)return sound+(x-0x580000);
 return NULL;
}
static uint32_t bus_read(uint32_t x,unsigned n){x&=0xffffff;reads++;if(n>1&&(x&1))stop("unaligned read");
 uint32_t v=0;for(unsigned i=0;i<n;i++){unsigned y=x+i;unsigned byte;
 if(y==0x480007){byte=0x8c|ee_status(&eeprom);dsw_reads++;if(dsw_reads<=8)printf("DSW PC=%06x VALUE=%02x\n",pc,byte);}
 else if(y>=0x480000&&y<0x480004)byte=0xff; /* idle controls */
 else if(y==0x480005)byte=0xff; /* idle coins/services */
 else if(y==0x480004){if(!(sys[8]&0x10))stop("field timing not modelled");byte=0x0e;}
 else if(y>=0x580000&&y<0x580020){uint8_t v8;if(y&1)byte=0;else {if(!sl_main_read(&link,(y-0x580000)/2,&v8))stop("unmodelled sound read");byte=v8;main_sound_reads++;if(main_sound_reads<=8||last_sound_read!=byte||zfailed||pc==0x25e70)printf("MAIN_SOUND_READ PC=%06x ADDR=%06x VALUE=%02x Z80_STALLED=%d\n",pc,y,byte,zfailed);last_sound_read=byte;if(zfailed)audio_boundary=1;}}
 else {unsigned char *p=region(y,0);if(!p){printf("UNMODELLED_READ %06x %u\n",x,n);stop("unmodelled read");}byte=*p;}v=(v<<8)|byte;}return v;}
static void bus_write(uint32_t x,uint32_t v,unsigned n){x&=0xffffff;writes++;if(n>1&&(x&1))stop("unaligned write");
 if(x>=0x380000&&x<0x3a0000)ramwrites++;else {devicewrites++;if(devicewrites==81)puts("DEVICE trace capped at 80 entries; counters continue");if(devicewrites<=80)printf("DEVICE %06x %u %08x\n",x,n,v&mask(n));}
 if(x==0x7c0000)return;
 if(x==0x540000||x==0x540001){if(x==0x540000){sl_irq(&link);if(zfailed)audio_boundary=1;}return;} /* watchdog and sound IRQ only observed */
 for(unsigned i=0;i<n;i++){unsigned y=x+i; if(y>=0x580000&&y<0x580020){if(!(y&1)){unsigned off=(y-0x580000)/2;uint8_t v8=(uint8_t)(v>>(8*(n-1-i)));if(off==1&&v8==0){unknown_sound_zero++;printf("SOUND_UNMAPPED_ZERO PC=%06x ADDR=%06x\n",pc,y);continue;}if(!sl_main_write(&link,off,v8))stop("unmodelled sound write");main_sound_writes++;printf("MAIN_SOUND_WRITE PC=%06x ADDR=%06x VALUE=%02x\n",pc,y,v8);}continue;}unsigned char *p=region(x+i,1);if(!p){printf("UNMODELLED_WRITE %06x %u\n",x,n);stop("unmodelled write");}*p=(unsigned char)(v>>(8*(n-1-i)));if(x+i==0x480009){bank=(*p>>7)&1u;if(!ee_pins(&eeprom,*p)){printf("EEPROM_UNMODELLED_COMMAND %03x\n",eeprom.acc);stop("EEPROM mutation or special command");}}}
}
/* 68000 MOVEM: reversed mask for predecrement, original base stored on 68000. */
static inline void movem(unsigned base,unsigned mode,unsigned load,unsigned n,unsigned bits,uint32_t addr){
 uint32_t original=a[base];
 for(unsigned i=0;i<16;i++)if(bits&(1u<<i)){
  unsigned r=mode==4?15-i:i;
  if(mode==4)addr-=n;
  if(load){uint32_t v=bus_read(addr,n);if(n==2)v=(uint32_t)(int32_t)(int16_t)v;if(r<8)d[r]=v;else a[r-8]=v;}
  else {uint32_t v=r<8?d[r]:r==base+8?original:a[r-8];bus_write(addr,v,n);}
  if(mode!=4)addr+=n;
 }
 if(mode==3||mode==4)a[base]=addr;
}
static inline void muldiv(unsigned reg,uint32_t source,unsigned divide){
 uint32_t v=source&65535u;
 if(!divide){d[reg]=(d[reg]&65535u)*v;nz(d[reg],4);return;}
 if(!v)stop("DIVU zero exception not modelled");
 uint32_t q=d[reg]/v,r=d[reg]%v;
 if(q>65535u){sr=(sr&~3u)|2u;return;} /* N,Z undefined on overflow: preserved */
 d[reg]=(r<<16)|q;nz(q,2);
}
