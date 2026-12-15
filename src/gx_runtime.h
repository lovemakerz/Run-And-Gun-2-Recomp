/* GX native bootstrap. No instruction interpreter. Board is intentionally strict. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "k056800_native.h"
#ifdef GX_INTEGRATED
#include "gx_board.h"
#ifdef GX_SOUND_CPU
static unsigned gx_instruction_cycles=4;
#endif
static GXBoard *gx_board;
#define mailbox (gx_board->mailbox)
static unsigned gx_halted;
#else
#ifdef GX_SOUND_CPU
static GXMirac mailbox;
#endif
#endif
static uint32_t d[8],a[8],sr=0x2704,pc,usp,isp,msp,vbr,cacr,caar,sfc,dfc;
static uint8_t memory[0x1000000];
static uint64_t steps,reads,writes,step_limit=1000000,trace_limit=0;
static uint64_t trace_count;
static uint32_t trace_start_pc;
static unsigned trace_armed=1;
static const char *trace_path;
static FILE *trace;
static _Noreturn void stop(const char *reason){
 printf("GX_NATIVE_STOP pc=%08x steps=%" PRIu64 " reads=%" PRIu64 " writes=%" PRIu64 " reason=%s\n",pc,steps,reads,writes,reason);
 printf("STATE sr=%04x",sr);for(int i=0;i<8;i++)printf(" d%d=%08x",i,d[i]);for(int i=0;i<8;i++)printf(" a%d=%08x",i,a[i]);puts("");
 if(trace){fclose(trace);}
#ifdef GX_INTEGRATED
 gx_board_abort(gx_board,
#ifdef GX_SOUND_CPU
 1,
#else
 0,
#endif
 pc,reason);
#else
 exit(strcmp(reason,"instruction budget reached")==0?0:3);
#endif
}
#include "alu_v104.h"
static unsigned mapped_ram(uint32_t x){
#ifdef GX_SOUND_CPU
 return x>=0x100000&&x<0x110000;
#else
 return (x>=0xc00000&&x<0xc20000)||(x>=0xd20000&&x<0xd24000)||(x>=0xd90000&&x<0xd98000)||(x>=0xda0000&&x<0xda4000)||(x>=0xe00000&&x<0xe00020)||(x>=0xe60000&&x<0xe61000)||(x>=0xe80000&&x<0xe88000)||(x>=0xea0000&&x<0xea8000)||(x>=0xf00000&&x<0xf08000);
#endif
}
static unsigned mapped_rom(uint32_t x){
#ifdef GX_SOUND_CPU
 return x<0x40000;
#else
 return x<0x20000||(x>=0x200000&&x<0x300000)||(x>=0x400000&&x<0x600000);
#endif
}
static unsigned gx_register_write(uint32_t x){
#ifdef GX_SOUND_CPU
 return (x>=0x200000&&x<0x200500)||(x>=0x580000&&x<0x580002)||(x>=0x500000&&x<0x500002);
#else
 return (x>=0xd40000&&x<0xd40040)||(x>=0xd44000&&x<0xd44010)||(x>=0xd48000&&x<0xd48008)||(x>=0xd4a010&&x<0xd4a020)||(x>=0xd4c000&&x<0xd4c020)||(x>=0xd4e000&&x<0xd4e020)||(x>=0xd50000&&x<0xd50100)||(x>=0xd56000&&x<0xd56004)||(x>=0xd58000&&x<0xd58004)||(x>=0xd80000&&x<0xd80020)||(x>=0xe20000&&x<0xe20004)||(x>=0xe40000&&x<0xe40004);
#endif
}
static uint32_t bus_read(uint32_t x,unsigned n){
 x&=0xffffff;reads++;uint32_t value=0;
 for(unsigned i=0;i<n;i++){
  uint32_t addr=(x+i)&0xffffff;
#ifdef GX_SOUND_CPU
  if(addr>=0x400000&&addr<0x400020){uint8_t v=(addr&1)?gx_mirac_sound_read(&mailbox,(addr-0x400000)/2):0;value=(value<<8)|v;
#ifdef GX_INTEGRATED
   if(addr&1){gx_board->mailbox_reads[1]++;gx_board_mail_log(gx_board,1,0,(addr-0x400000)/2,v);}
#endif
   continue;}
#ifdef GX_INTEGRATED
  if(addr==0x300001){uint8_t v=gx_dsp_host_read(&gx_board->dsp);printf("GX_DSP_HOST value=%02x pending=%u index=%u pc=%08x variant=%u\n",v,gx_board->dsp.host_pending,gx_board->dsp.index,pc,gx_board->dsp.code_variant);value=(value<<8)|v;continue;}
  if(addr==0x500000){value<<=8;continue;}
  if(addr==0x500001){value=(value<<8)|gx_dsp_status(&gx_board->dsp);continue;}
  if(addr>=0x200000&&addr<0x200500){uint8_t v;unsigned chip=(addr&1)?1:0,reg=(addr-0x200000)/2;if(reg>=0x230){value<<=8;continue;}if(!pcm_read(&gx_board->pcm[chip],reg,gx_board->samples,sizeof gx_board->samples,&v))stop("K054539 sample ROM read outside verified data");value=(value<<8)|v;gx_board->pcm_reads++;continue;}
#endif
#else
#ifdef GX_INTEGRATED
  if(addr>=0xd4c000&&addr<0xd4c020){value=(value<<8)|((addr&1)?0:gx_video_ccu_read(&gx_board->video,(addr-0xd4c000)/2));continue;}
  if(addr>=0xec0000&&addr<0xec0004){value=(value<<8)|(gx_board->video.monitor_phase?0:0xff);continue;}
  if(addr>=0xda0000&&addr<0xda4000){value=(value<<8)|gx_tile_read(&gx_board->tiles,addr);continue;}
  if(addr>=0xd5a000&&addr<0xd5a004){unsigned port=addr-0xd5a000;uint8_t v=port<3?(uint8_t)(gx_board->dsw>>(24-8*port)):(uint8_t)((gx_board->rdport_status&0xfe)|gx_ee_do(&gx_board->eeprom));value=(value<<8)|v;continue;}
  if(addr>=0xd5c000&&addr<0xd5c004){value=(value<<8)|(uint8_t)(gx_board->inputs>>(24-8*(addr-0xd5c000)));continue;}
  if(addr>=0xd5e000&&addr<0xd5e004){value=(value<<8)|(uint8_t)(gx_board->service>>(24-8*(addr-0xd5e000)));continue;}
  if(addr>=0xd52000&&addr<0xd52020){uint8_t v=(addr&1)?0:gx_mirac_host_read(&mailbox,(addr-0xd52000)/2);value=(value<<8)|v;if(!(addr&1)){gx_board->mailbox_reads[0]++;gx_board_mail_log(gx_board,0,0,(addr-0xd52000)/2,v);}continue;}
#endif
#endif
  if(!mapped_rom(addr)&&!mapped_ram(addr)){printf("GX_BUS_READ pc=%08x addr=%08x size=%u\n",pc,x,n);stop("unmodelled GX device read");}
  value=(value<<8)|memory[addr];
 }return value;
}
static void bus_write(uint32_t x,uint32_t value,unsigned n){
 x&=0xffffff;writes++;
#if defined(GX_INTEGRATED) && !defined(GX_SOUND_CPU)
 if(x>=0xcc0000&&x<0xcc0008){
  if((n!=1&&n!=2&&n!=4)||(x&3)+n>4||(n==2&&(x&1)))stop("unaligned GX type4 access");
  uint32_t device_data=value<<(8*(4-n-(x&3)));
  int32_t op=gx_board->protection.opcode;
  int result=gx_type4_write(&gx_board->protection,(x-0xcc0000)/4,device_data,memory+0xc00000,0x20000,memory+0xd20000,0x4000);
  if(result<0){printf("GX_PROTECTION_REJECT opcode=%04x param=%04x\n",(unsigned)op,gx_board->protection.param);stop(result==-1?"unknown GX type4 command":"GX type4 memory range");}
  if(result==1&&op==0x0a56){const char *dump=getenv("GX_PROTECTION_PRIVATE_DUMP");if(dump){FILE *f=fopen(dump,"wb");if(f){size_t got=fwrite(memory+0xc01000,1,0x800,f);if(fclose(f)||got!=0x800)fputs("GX_PROTECTION_DUMP_FAILED\n",stderr);}}}
  if(result){printf("%s opcode=%04x param=%04x pc=%08x\n",result==2?"GX_PROTECTION_REFERENCE_NOOP":"GX_PROTECTION_DONE",(unsigned)op,gx_board->protection.param,pc);if(gx_board->irq_mask&0x10){gx_board->rdport_status&=(uint8_t)~8;gx_board->main_irq_pending|=1u<<4;}}
  return;
 }
#endif
 for(unsigned i=0;i<n;i++){
  uint32_t addr=(x+i)&0xffffff;
#ifdef GX_SOUND_CPU
  if(addr>=0x400000&&addr<0x400020){if(addr&1){uint8_t v=(uint8_t)(value>>(8*(n-1-i)));gx_mirac_sound_write(&mailbox,(addr-0x400000)/2,v);
#ifdef GX_INTEGRATED
   gx_board->mailbox_writes[1]++;gx_board_mail_log(gx_board,1,1,(addr-0x400000)/2,v);
#endif
  }continue;}
#ifdef GX_INTEGRATED
  if(addr==0x300001){if(!gx_dsp_byte(&gx_board->dsp,(uint8_t)(value>>(8*(n-1-i)))))stop("DSP coefficient queue full");continue;}
  if(addr==0x500000)continue;
  if(addr==0x500001){unsigned v=(uint8_t)(value>>(8*(n-1-i)));gx_dsp_control(&gx_board->dsp,v);if(!(v&1))gx_board->sound_irq=0;continue;}
  if(addr>=0x200000&&addr<0x200500){unsigned chip=(addr&1)?1:0,reg=(addr-0x200000)/2;if(reg<0x230){uint8_t v=(uint8_t)(value>>(8*(n-1-i)));pcm_write(&gx_board->pcm[chip],reg,v);gx_pcm_timer_write(&gx_board->pcm_timer[chip],reg,v);gx_board->pcm_writes++;}continue;}
#endif
#else
#ifdef GX_INTEGRATED
  if(addr>=0xda0000&&addr<0xda4000){gx_tile_write(&gx_board->tiles,addr,(uint8_t)(value>>(8*(n-1-i))));continue;}
  if(addr>=0xd40000&&addr<0xd40040)gx_tile_reg(&gx_board->tiles,addr-0xd40000,(uint8_t)(value>>(8*(n-1-i))));
  if(addr>=0xd4c000&&addr<0xd4c020&&!(addr&1))gx_video_ccu_write(&gx_board->video,(addr-0xd4c000)/2,(uint8_t)(value>>(8*(n-1-i))),&gx_board->main_irq_pending);
  if(addr==0xd48005)gx_board->video.dma_enabled=!!((value>>(8*(n-1-i)))&0x10);
  if(addr>=0xd52000&&addr<0xd52020){if(!(addr&1)){uint8_t v=(uint8_t)(value>>(8*(n-1-i)));gx_mirac_host_write(&mailbox,(addr-0xd52000)/2,v);gx_board->mailbox_writes[0]++;gx_board_mail_log(gx_board,0,1,(addr-0xd52000)/2,v);}continue;}
#endif
#endif
  if(!mapped_ram(addr)&&!gx_register_write(addr)){printf("GX_BUS_WRITE pc=%08x addr=%08x size=%u value=%08x\n",pc,x,n,value);stop("unmodelled GX device write");}
  if(addr==0xd58001){
#ifdef GX_INTEGRATED
   unsigned enabled=!!((value>>(8*(n-1-i)))&0x40);
   if(enabled&&!gx_board->sound_enabled){gx_board->sound_generation++;gx_board->releases++;printf("GX_SOUND_RELEASE main_pc=%08x main_steps=%" PRIu64 " generation=%u\n",pc,steps,gx_board->sound_generation);}
   if(!enabled&&gx_board->sound_enabled){gx_board->resets++;gx_dsp_reset(&gx_board->dsp);gx_board->dsp.control=0;gx_board->sound_irq=0;}
   gx_board->sound_enabled=enabled;
   gx_board->video.pixel_select=(uint8_t)(value>>(8*(n-1-i)))&3;
#else
   if((value>>(8*(n-1-i)))&0x40){stop("sound CPU release requires translated audio scheduler");}
#endif
  }
#ifdef GX_INTEGRATED
#ifndef GX_SOUND_CPU
  if(addr==0xd56000)gx_ee_pins(&gx_board->eeprom,(uint8_t)(value>>(8*(n-1-i))));
  if(addr==0xd56001){gx_board->irq_mask=(uint8_t)(value>>(8*(n-1-i)));gx_video_mask(&gx_board->video,gx_board->irq_mask);}
#endif
#endif
  memory[addr]=(uint8_t)(value>>(8*(n-1-i)));
 }
}
static void require_supervisor(void){if(!(sr&0x2000))stop("privilege exception not integrated");}
static void gx_reset_peripherals(void){puts("GX_RESET peripherals=not-yet-integrated; startup reset recorded");}
static uint32_t *stack_bank(uint32_t status){return !(status&0x2000)?&usp:(status&0x1000)?&msp:&isp;}
static void set_sr(uint32_t value){uint32_t *old=stack_bank(sr),*next=stack_bank(value);if(old!=next){*old=a[7];a[7]=*next;}sr=value&0xf71f;}
static uint32_t control_read(unsigned reg){switch(reg){case 0:return sfc;case 1:return dfc;case 2:return cacr;case 0x800:return usp;case 0x801:return vbr;case 0x802:return caar;case 0x803:return (sr&0x3000)==0x3000?a[7]:msp;case 0x804:return (sr&0x3000)==0x2000?a[7]:isp;}stop("control register");}
static void control_write(unsigned reg,uint32_t value){switch(reg){case 0:sfc=value&7;break;case 1:dfc=value&7;break;case 2:cacr=value&3;break;case 0x800:usp=value;break;case 0x801:vbr=value;break;case 0x802:caar=value&0xfc;break;case 0x803:msp=value;if((sr&0x3000)==0x3000)a[7]=value;break;case 0x804:isp=value;if((sr&0x3000)==0x2000)a[7]=value;break;default:stop("control register");}}
static void move_usp(unsigned reg,unsigned from){require_supervisor();if(from)a[reg]=usp;else usp=a[reg];}
static uint32_t rte(void){require_supervisor();uint32_t status=bus_read(a[7],2),next=bus_read(a[7]+2,4);
#ifdef GX_SOUND_CPU
 a[7]+=6;
#else
 uint32_t format=bus_read(a[7]+6,2);if(format&0xf000)stop("complex 68020 RTE frame");a[7]+=8;
#endif
 set_sr(status);return next;
}
static uint32_t exception_enter(unsigned vector,uint32_t next){uint32_t old=sr;set_sr((old&~0xc000u)|0x2000u);
#ifndef GX_SOUND_CPU
 a[7]-=2;bus_write(a[7],vector*4,2);
#endif
 a[7]-=4;bus_write(a[7],next,4);a[7]-=2;bus_write(a[7],old,2);return bus_read(vbr+vector*4,4);}
/* Fixed DIVL arithmetic used by translated 68020 instructions. Magnitude
   division avoids host INT64_MIN/-1 undefined behavior. MAME/Musashi flags
   and register order; quotient overflow leaves destinations unchanged. */
static inline void gx_divl(uint32_t src,unsigned low,unsigned high,unsigned sign,unsigned wide){
 uint64_t bits=wide?((uint64_t)d[high]<<32)|d[low]:d[low],quotient,remainder;
 if(sign){
  if(!wide)bits=(uint64_t)(int64_t)(int32_t)bits;
  unsigned negative=(unsigned)(bits>>63),div_negative=src>>31;
  uint64_t magnitude=negative?UINT64_C(0)-bits:bits;
  uint64_t divisor=div_negative?(uint32_t)(0u-src):src;
  uint64_t q=magnitude/divisor,rem=magnitude%divisor;
  unsigned qnegative=negative^div_negative;
  if(wide&&q>(qnegative?UINT64_C(0x80000000):UINT64_C(0x7fffffff))){sr|=2;return;}
  quotient=qnegative?UINT64_C(0)-q:q;remainder=negative?UINT64_C(0)-rem:rem;
 }else{
  quotient=bits/src;remainder=bits%src;if(wide&&quotient>UINT32_MAX){sr|=2;return;}
 }
 d[high]=(uint32_t)remainder;d[low]=(uint32_t)quotient;nz((uint32_t)quotient,4);
}
static void tick(uint32_t p){
 pc=p;if(steps>=step_limit)stop("instruction budget reached");
 if(!trace_armed&&pc==trace_start_pc)trace_armed=1;
 if(trace&&trace_armed&&trace_count<trace_limit){fprintf(trace,"%08x %04x",pc,sr);for(int i=0;i<8;i++)fprintf(trace," %08x",d[i]);for(int i=0;i<8;i++)fprintf(trace," %08x",a[i]);fputc('\n',trace);trace_count++;}
 steps++;
}
#ifdef GX_INTEGRATED
static void gx_wait_irq(void){gx_halted=1;
#ifdef GX_SOUND_CPU
 gx_board->stop_waits[1]++;
#else
 gx_board->stop_waits[0]++;
#endif
}
static void gx_accept_irq(void){
 unsigned level;
#ifdef GX_SOUND_CPU
 level=gx_board->sound_irq;if(!level&&mailbox.pending&&mailbox.enabled)level=1;
#else
 level=0;for(unsigned i=7;i;i--)if(gx_board->main_irq_pending&(1u<<i)){level=i;break;}
#endif
 if(level&&level>((sr>>8)&7)){
  if(sr&0x1000)stop("68020 master IRQ frame not yet integrated");
  pc=exception_enter(24+level,pc);sr=(sr&~0x700u)|(level<<8);gx_halted=0;
#ifdef GX_SOUND_CPU
  gx_board->irq_delivered[1]++;
#else
  gx_board->irq_delivered[0]++;
  gx_board->main_irq_pending&=~(1u<<level);
#endif
 }
}
#else
static void gx_wait_irq(void){stop("STOP waiting for IRQ; standalone probe has no scheduler");}
#endif
#include "helpers_v104.h"
static int gx_init(int argc,char **argv){
 if(argc<2){fputs("Native GX CPU bootstrap; not yet a playable game. Image argument required.\n",stderr);return 0;}
 FILE *f=fopen(argv[1],"rb");if(!f)return 0;size_t n=fread(memory,1,0x800000,f);int extra=fgetc(f);fclose(f);if(n!=0x800000||extra!=EOF)return 0;
 if(argc>2){step_limit=strtoull(argv[2],NULL,0);}if(argc>3){trace_path=argv[3];trace=fopen(trace_path,"w");if(!trace)return 0;trace_limit=argc>4?strtoull(argv[4],NULL,0):2000;}
#ifdef GX_INTEGRATED
#ifdef GX_SOUND_CPU
 trace_path=getenv("GX_SOUND_TRACE");
#else
 trace_path=getenv("GX_MAIN_TRACE");
#endif
 if(trace_path){trace=fopen(trace_path,"w");if(!trace)return 0;const char *limit=getenv("GX_TRACE_LIMIT");trace_limit=limit?strtoull(limit,NULL,0):500000;}
 const char *start=getenv("GX_TRACE_START_PC");if(start){trace_start_pc=(uint32_t)strtoul(start,NULL,0);trace_armed=0;}
#endif
 a[7]=bus_read(0,4);isp=a[7];pc=bus_read(4,4);
#ifdef GX_SOUND_CPU
 puts("GX_NATIVE_BEGIN interpreter=0 jit=0 cpu=68000-sound hardware=incomplete");
#else
 puts("GX_NATIVE_BEGIN interpreter=0 jit=0 cpu=68EC020 hardware=incomplete");
#endif
 return 1;
}
