/* Experimental board model, approximate timing, experimental audio output, writable ER5911 EEPROM. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "eeprom_v078.h"
#include "inputs_v046.h"
static unsigned interactive_session;
#include "z80_runtime_v052.h"
#include "pcm_progress_v041.h"
#include "audio_wav_v053.h"
#include "audio_live_v071.h"
static PCMProgress pcm_progress[2];
static void rg_pcm_observe_write(unsigned chip,unsigned r,uint8_t value){
 if((r==0x214||r==0x215)&&!(pcm[chip].reg[0x22f]&128))
  for(unsigned ch=0;ch<8;ch++)if(value&(1u<<ch))rg_dpcm_reset(&rg_wav_mix,chip,ch);
}
static unsigned pcm_progress_enabled,pcm_phase;
static void pcm_progress_init(void){const char *v=getenv("RUNGUN_PCM_ADVANCE");pcm_progress_enabled=v&&strcmp(v,"1")==0;if(pcm_progress_enabled){rg_mix_init(&rg_wav_mix);const char *wet=getenv("RUNGUN_REVERB");rg_mix_set_wet(&rg_wav_mix,!wet||strcmp(wet,"0"));rg_wav_init();rg_audio_live_init();}}
static inline void pcm_progress_tick(void){if(pcm_progress_enabled&&pg_clock(&pcm_phase,4)){RGMix *mix=(rg_wav_file||rg_audio_live_active())?&rg_wav_mix:NULL;pg_sample_v052(&pcm[0],&pcm_progress[0],samples,sizeof samples,mix,0);pg_sample_v052(&pcm[1],&pcm_progress[1],samples,sizeof samples,mix,1);if(mix){int16_t stereo[2];rg_mix_sample(mix,pcm,samples,sizeof samples,stereo);rg_wav_sample(stereo);rg_audio_live_sample(stereo);}}}
static void zstep(void);
static unsigned main_sound_reads,main_sound_writes;
static unsigned last_sound_read=256;
static int audio_boundary;
static void audio_tick(void){if(zfailed)return;if(setjmp(zescape)==0){at_advance(&timer0,4);pcm_progress_tick();if(zinterrupt())return;if(!zhalted){zstep();if(zei_delay)zei_delay--;}}}
static int read_exact(const char *p,void *buf,size_t size){FILE *f=fopen(p,"rb");if(!f)return 0;size_t n=fread(buf,1,size,f);int c=fgetc(f);fclose(f);return n==size&&c==EOF;}
static int load_audio(const char *z,const char *s){return read_exact(z,zrom,sizeof zrom)&&read_exact(s,samples,sizeof samples);}
static Eeprom eeprom;
static const char *ee_save_path;
static unsigned ee_last_write,ee_idle_frames;
static void ee_checkpoint(int force){
 if(!ee_save_path)return;
 if(eeprom.writes!=ee_last_write){ee_last_write=eeprom.writes;ee_idle_frames=0;}
 else if(ee_idle_frames<120)ee_idle_frames++;
 if(eeprom.dirty&&(force||(!eeprom.cs&&!eeprom.busy&&ee_idle_frames==120))){
  if(ee_save(&eeprom,ee_save_path))fprintf(stderr,"EEPROM_SAVED writes=%u bytes=128\n",eeprom.writes);
  else {fputs("EEPROM_SAVE_FAILED local file not replaced\n",stderr);ee_idle_frames=0;}
 }
}
static void ee_report(void){fprintf(stderr,"EEPROM_RESULT commands=%u reads=%u writes=%u blocked=%u invalid=%u dirty=%u\n",eeprom.commands,eeprom.reads,eeprom.writes,eeprom.blocked,eeprom.invalid,eeprom.dirty);}

static unsigned dsw_reads;
static unsigned ee_check_seen;
static uint32_t d[8],a[8],sr=0x2700,pc,unique;
static unsigned long long steps,writes,reads,ramwrites,devicewrites;
static unsigned char visited[0x300000/2];
static unsigned char rom[0x300000],ram[0x20000],sys[32],ccu[32],sprite[2][0x2000],ttl[2][0x2000],palette[2][0x800],roz[2][0x10000],line[0x800],objreg[16],objctrl[8],rozctrl[32],sound[32];
static unsigned bank, unknown_sound_zero, palette_gap_writes;
#include "bios_readback_v081.h"
static unsigned char rg_bios_sprites[0x800000],rg_bios_terrain[0x200000];
static unsigned rg_bios_assets_ready;
static unsigned long long rg_bios_sprite_reads,rg_bios_terrain_reads;
static int rg_bios_trace;
static int rg_bios_load(void){
 const char *sp=getenv("RUNGUN_GFX_SPRITES"),*te=getenv("RUNGUN_GFX_TERRAIN");
 if(!sp||!te)return 0;
 rg_bios_assets_ready=read_exact(sp,rg_bios_sprites,sizeof rg_bios_sprites)&&read_exact(te,rg_bios_terrain,sizeof rg_bios_terrain);
 return rg_bios_assets_ready;
}
static unsigned dma_bank;
/* MAME rungun_map: no device between palette end and work RAM. */
static inline int palette_gap(uint32_t addr){return addr>=0x300800u && addr<0x380000u;}
#ifdef RG_LIVE
#include "live_v050.h"
static unsigned vblank_count;
#include "sprite_trace_v068.h"
#include "crowd_projection_v070.h"
extern void rg_crowd_write(unsigned frame,unsigned bank,unsigned slot,unsigned original,unsigned other);
static inline unsigned rg_trace_compare(unsigned site,unsigned old,unsigned value){
 unsigned bound=rg_live_sprite_limit(site,old,value);
 rg_trace_projection(vblank_count+1,site,old,bound,value,a[0],a[1],a[5]);return bound;
}
static inline unsigned rg_trace_angle(unsigned site,unsigned old,unsigned value){
 rg_trace_projection(vblank_count+1,site,old,old,value,a[0],a[1],a[5]);return old;
}
static unsigned char live_snapshot[RG_FRAME_BYTES];
static void pack_live(void);
extern void rg_live_scene(unsigned mode,unsigned stage,unsigned sub);
extern unsigned rg_live_service(void);
static int live_start(void){int ok=rg_live_init();interactive_session=ok&&rg_live_manual();if(interactive_session){ee_save_path=getenv("RUNGUN_EEPROM_SAVE");atexit(ee_report);}return ok;}
static void live_frame(void){if(rg_live_enabled()){pack_live();rg_live_scene(sprite[dma_bank][0x1100],sprite[dma_bank][0x1101],sprite[dma_bank][0x1102]);if(!rg_live_frame(live_snapshot,sizeof live_snapshot,vblank_count)){ee_checkpoint(1);exit(0);}}}
#else
static int live_start(void){return 1;}
static inline void live_frame(void){}
static inline unsigned rg_trace_compare(unsigned site,unsigned old,unsigned value){(void)site;(void)value;return old;}
static inline unsigned rg_trace_angle(unsigned site,unsigned old,unsigned value){(void)site;(void)value;return old;}
#endif
static const char *palette_path,*video_path,*checkpoint_video_path,*intro_video_path;
static unsigned char sprite_dma[0x1000];
static unsigned dma_count;
static inline void capture_dma(unsigned display_bank){dma_bank=(sys[8]&0x10)?1:display_bank;memcpy(sprite_dma,sprite[dma_bank],sizeof sprite_dma);dma_count++;
#ifdef RG_LIVE
 rg_trace_dma(vblank_count+1,dma_bank);
#endif
}
static int save_video(const char *path){
 if(!path)return 1;
 FILE *f=fopen(path,"wb");if(!f)return 0;
 int ok=fwrite("RGV10",1,5,f)==5 && fwrite(palette,1,sizeof palette,f)==sizeof palette && fwrite(ttl,1,sizeof ttl,f)==sizeof ttl && fwrite(sprite_dma,1,sizeof sprite_dma,f)==sizeof sprite_dma && fwrite("EXT11",1,5,f)==5 && fwrite(roz,1,sizeof roz,f)==sizeof roz && fwrite(line,1,sizeof line,f)==sizeof line && fwrite(rozctrl,1,sizeof rozctrl,f)==sizeof rozctrl && fwrite(sys,1,sizeof sys,f)==sizeof sys && fwrite(objreg,1,sizeof objreg,f)==sizeof objreg && fwrite(objctrl,1,sizeof objctrl,f)==sizeof objctrl;
 if(fclose(f)!=0)ok=0;
 return ok;
}
#ifdef RG_LIVE
static void pack_live(void){
 size_t pos=0;
 #define PUT_DATA(src,n) do{memcpy(live_snapshot+pos,(src),(n));pos+=(n);}while(0)
 PUT_DATA("RGV10",5);PUT_DATA(palette,sizeof palette);PUT_DATA(ttl,sizeof ttl);PUT_DATA(sprite_dma,sizeof sprite_dma);PUT_DATA("EXT11",5);PUT_DATA(roz,sizeof roz);PUT_DATA(line,sizeof line);PUT_DATA(rozctrl,sizeof rozctrl);PUT_DATA(sys,sizeof sys);PUT_DATA(objreg,sizeof objreg);PUT_DATA(objctrl,sizeof objctrl);
 #undef PUT_DATA
 if(pos!=sizeof live_snapshot)abort();
}
#endif
static inline unsigned expand5(unsigned v){return (v<<3)|(v>>2);}
static int save_palette(const char *path){
 if(!path)return 1;
 FILE *f=fopen(path,"wb");if(!f)return 0;
 int ok=fprintf(f,"P6\n512 256\n255\n")>0;
 for(unsigned y=0;y<256&&ok;y++)for(unsigned x=0;x<512;x++){
  unsigned b=x/256,i=(y/8)*32+(x%256)/8,v=(palette[b][2*i]<<8)|palette[b][2*i+1];
  unsigned char rgb[3]={(unsigned char)expand5(v&31),(unsigned char)expand5((v>>5)&31),(unsigned char)expand5((v>>10)&31)};
  if(fwrite(rgb,1,3,f)!=3){ok=0;break;}
 }
 if(fclose(f)!=0)ok=0;
 return ok;
}
static uint32_t usp,ssp;
static unsigned irq5_pending,irq5_count,vblank_count,video_cycles,video_line;
static inline void set_sr(uint32_t value){
 value&=0xa71fu;
 if((sr^value)&0x2000u){if(sr&0x2000u){ssp=a[7];a[7]=usp;}else{usp=a[7];a[7]=ssp;}}
 sr=value;
}
/* Observational only: inspect replay callback and RAM, never change emulated state. */
static unsigned replay_diag;
static unsigned replay_watch,watch_begin=13000,watch_end=72000,watch_interval=40;
static unsigned watch_enqueues,watch_dequeues,watch_mode_dispatch,watch_irqs;
static unsigned watch_last_mode[2]={256,256},watch_last_stage[2]={256,256};
static unsigned watch_last_sub[2]={256,256};
static unsigned watch_last_flag[2]={256,256};
static uint32_t watch_be32(const unsigned char *p){return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static unsigned watch_be16(const unsigned char *p){return ((unsigned)p[0]<<8)|p[1];}
static int watch_active(void){return replay_watch&&vblank_count>=watch_begin&&vblank_count<=watch_end;}
static void watch_init(void){
 replay_watch=getenv("RUNGUN_REPLAY_WATCH")!=NULL;
 const char *b=getenv("RUNGUN_WATCH_BEGIN"),*e=getenv("RUNGUN_WATCH_END");
 if(b)watch_begin=(unsigned)strtoul(b,NULL,10);
 if(e)watch_end=(unsigned)strtoul(e,NULL,10);
}
static void watch_tick(uint32_t p){
 if(!watch_active())return;
 if(p==0x200000)watch_enqueues++;
 if(p==0xae6)watch_dequeues++;
 if(p==0x2082)watch_mode_dispatch++;
 if(p==0x1e9e)watch_irqs++;
}
static void watch_report(void){
 if(!watch_active())return;
 unsigned changed=0;
 for(unsigned b=0;b<2;b++){
  const unsigned char *s=sprite[b]+0x1100;
  if(watch_last_mode[b]!=s[0]||watch_last_stage[b]!=s[1]||watch_last_sub[b]!=s[2]||watch_last_flag[b]!=s[0x2a])changed=1;
  watch_last_mode[b]=s[0];watch_last_stage[b]=s[1];watch_last_sub[b]=s[2];watch_last_flag[b]=s[0x2a];
 }
 if(!changed&&vblank_count%watch_interval)return;
 uint32_t producer=watch_be32(ram+0x560),consumer=watch_be32(ram+0x564);
 unsigned valid=consumer>=0x380100&&consumer<=0x3802fe&&!(consumer&1);
 printf("REPLAY_WATCH frame=%u bank=%u sys8=%02x qwrite=%06x qread=%06x qword=%04x enqueue=%u consume=%u mode_dispatch=%u irq=%u r0901=%02x r0614=%02x r0680=%02x",vblank_count,bank,sys[8],producer,consumer,valid?watch_be16(ram+consumer-0x380000):0,watch_enqueues,watch_dequeues,watch_mode_dispatch,watch_irqs,ram[0x901],ram[0x614],ram[0x680]);
 for(unsigned b=0;b<2;b++){
  const unsigned char *s=sprite[b]+0x1100;
  printf(" b%u=",b);for(unsigned i=0;i<0x34;i++)printf("%02x",s[i]);
 }
 puts("");
 watch_enqueues=watch_dequeues=watch_mode_dispatch=watch_irqs=0;
}


#include "replay_probe_v045.h"
static unsigned replay_calls[0x300000/2];
static void replay_report(void){
 if(!replay_diag || !input_demo || vblank_count<13000 || vblank_count%200)return;
 printf("REPLAY_DIAG frame=%u pc=%06x sr=%04x callback=",vblank_count,pc,sr);
 for(unsigned i=0;i<4;i++)printf("%02x",ram[0x564+i]);
 printf(" irq=%u zpc=%04x response=%02x\n",irq5_count,zpc,link.response);
 for(unsigned k=0;k<8;k++){unsigned best=0;for(unsigned i=1;i<sizeof replay_calls/sizeof replay_calls[0];i++)if(replay_calls[i]>replay_calls[best])best=i;if(!replay_calls[best])break;printf("REPLAY_CALL %06x count=%u\n",best*2,replay_calls[best]);replay_calls[best]=0;}
 memset(replay_calls,0,sizeof replay_calls);
 if(video_path){char path[4096];int n=snprintf(path,sizeof path,"%s.replay%05u",video_path,vblank_count);if(n>0&&(size_t)n<sizeof path){FILE *f=fopen(path,"wb");if(f){size_t written=fwrite(ram,1,sizeof ram,f);int rc=fclose(f);if(written!=sizeof ram||rc)fputs("REPLAY_EXPORT_FAILED\n",stderr);}}}
}
static inline void video_tick(void){
 /* 4 estimated main cycles per instruction; 1024 main cycles/scanline. */
 video_cycles+=4;
 if(video_cycles>=1024){video_cycles-=1024;video_line=(video_line+1)%264;
  if(video_line==248){capture_dma(vblank_count&1);vblank_count++;ee_checkpoint(0);watch_report();replay_report();live_frame();if(vblank_count>=4200 && vblank_count%10==0 && input_demo){uint32_t h=2166136261u;for(size_t i=0;i<sizeof ram;i++)h=(h^ram[i])*16777619u;printf("RAM_FRAME %u %08x\n",vblank_count,h);if(video_path&&vblank_count<=5200){char name[4096];int n=snprintf(name,sizeof name,"%s.ram%04u",video_path,vblank_count);if(n>0&&(size_t)n<sizeof name){FILE *f=fopen(name,"wb");if(f){size_t written=fwrite(ram,1,sizeof ram,f);int rc=fclose(f);if(written!=sizeof ram||rc)fputs("RAM_EXPORT_FAILED\n",stderr);}}}}if(!interactive_session && vblank_count>=960 && vblank_count<= (input_demo?(input_multi_period?72000u:18000u):6000u) && vblank_count%40==0 && video_path){char path[4096];int n=snprintf(path,sizeof path,"%s.frame%04u",video_path,vblank_count);if(n>0 && (size_t)n<sizeof path && !save_video(path))fputs("FRAME_EXPORT_FAILED\n",stderr);}if(sys[8]&4)irq5_pending=1;}
 }
}
static inline int irq5_ready(void){return irq5_pending&&(sys[8]&4)&&((sr>>8)&7)<5;}

static unsigned count_nonzero(const unsigned char *p,size_t n){unsigned c=0;for(size_t i=0;i<n;i++)c+=p[i]!=0;return c;}
static uint32_t mask(unsigned n){return n==4?UINT32_MAX:(1u<<(8*n))-1u;}
static void nz(uint32_t v,unsigned n){v&=mask(n);sr=(sr&~15u)|(v==0?4u:0u)|(v&(1u<<(8*n-1))?8u:0u);}
/* ALU flags: X N Z V C, CMP preserves X. */
static inline uint32_t alu_sub(uint32_t x,uint32_t y,unsigned n,int extend){uint32_t m=mask(n),sign=1u<<(8*n-1);x&=m;y&=m;uint32_t r=(x-y)&m;unsigned c=y>x,v=!!((x^y)&(x^r)&sign);nz(r,n);sr|=c|(v<<1);if(extend)sr=(sr&~16u)|(c<<4);return r;}
static inline uint32_t alu_add(uint32_t x,uint32_t y,unsigned n){uint32_t m=mask(n),sign=1u<<(8*n-1);x&=m;y&=m;uint64_t sum=(uint64_t)x+y;uint32_t r=(uint32_t)sum&m;unsigned c=sum>m,v=!!(~(x^y)&(x^r)&sign);nz(r,n);sr=(sr&~16u)|c|(v<<1)|(c<<4);return r;}
static inline uint32_t shift_op(uint32_t x,unsigned n,unsigned count,unsigned kind,int left){uint32_t m=mask(n),sign=1u<<(8*n-1);x&=m;unsigned c=0,v=0,ex=!!(sr&16);for(unsigned i=0;i<count;i++){unsigned oldsign=!!(x&sign);c=left?oldsign:(x&1);unsigned in=kind==3?c:kind==2?ex:(!left&&kind==0?oldsign:0);x=left?((x<<1)|in)&m:(x>>1)|(in?sign:0);if(kind==0&&left&&oldsign!=!!(x&sign))v=1;if(kind!=3)ex=c;}nz(x,n);if(!count&&kind==2)c=ex;sr=(sr&~16u)|(ex<<4)|c|(v<<1);return x;}
static int cond(unsigned c){unsigned n=!!(sr&8),z=!!(sr&4),v=!!(sr&2),k=!!(sr&1); switch(c){case 2:return !k&&!z;case 3:return k||z;case 4:return !k;case 5:return k;case 6:return !z;case 7:return z;case 8:return !v;case 9:return v;case 10:return !n;case 11:return n;case 12:return n==v;case 13:return n!=v;case 14:return !z&&n==v;case 15:return z||n!=v;default:return c==0;}}
static _Noreturn void stop(const char *reason){if(pcm_progress_enabled)printf("PCM_PROGRESS ticks=%llu ends=%llu/%llu loops=%llu/%llu formats=%llu/%llu active=%02x/%02x\n",(unsigned long long)pcm_progress[0].ticks,(unsigned long long)pcm_progress[0].ends,(unsigned long long)pcm_progress[1].ends,(unsigned long long)pcm_progress[0].loops,(unsigned long long)pcm_progress[1].loops,(unsigned long long)pcm_progress[0].bad_format,(unsigned long long)pcm_progress[1].bad_format,pcm[0].reg[0x22c],pcm[1].reg[0x22c]);printf("STOP PC=%06x STEPS=%llu WRITES=%llu READS=%llu RAM_WRITES=%llu DEVICE_WRITES=%llu UNIQUE=%u D0=%08x SR=%04x A0=%08x SP=%08x REASON=%s\n",pc,steps,writes,reads,ramwrites,devicewrites,unique,d[0],sr,a[0],a[7],reason);printf("EEPROM commands=%u reads=%u DSW_reads=%u\n",eeprom.commands,eeprom.reads,dsw_reads);printf("SYNC main_reads=%u main_writes=%u irq_requests=%u z80_steps=%llu z80_stalled=%d response=%02x reason=%s\n",main_sound_reads,main_sound_writes,link.requests,zsteps,zfailed,link.response,zreason?zreason:"none");printf("PCM writes=%u/%u reads=%u/%u keyoff=%u/%u timer=%02x/%02x control=%02x/%02x\n",pcm[0].writes,pcm[1].writes,pcm[0].reads,pcm[1].reads,pcm[0].keyoff,pcm[1].keyoff,pcm[0].reg[0x227],pcm[1].reg[0x227],pcm[0].reg[0x22f],pcm[1].reg[0x22f]);printf("IRQ delivered=%u NMI=%u timer_edges=%u timer_rises=%u pending=%u gate=%u\n",zirq_count,znmi_count,timer0.edges,timer0.rises,link.irq_pending,timer0.gate);printf("VIDEO bank=%u nonzero_bytes palette=%u/%u sprite=%u/%u ttl=%u/%u roz=%u/%u line=%u unknown_sound_zero=%u\n",bank,count_nonzero(palette[0],sizeof palette[0]),count_nonzero(palette[1],sizeof palette[1]),count_nonzero(sprite[0],sizeof sprite[0]),count_nonzero(sprite[1],sizeof sprite[1]),count_nonzero(ttl[0],sizeof ttl[0]),count_nonzero(ttl[1],sizeof ttl[1]),count_nonzero(roz[0],sizeof roz[0]),count_nonzero(roz[1],sizeof roz[1]),count_nonzero(line,sizeof line),unknown_sound_zero);printf("M68_IRQ frames=%u delivered=%u pending=%u line=%u USP=%08x SSP=%08x\n",vblank_count,irq5_count,irq5_pending,video_line,(sr&0x2000)?usp:a[7],(sr&0x2000)?a[7]:ssp);printf("DMA transfers=%u bank=%u nonzero_bytes=%u\n",dma_count,dma_bank,count_nonzero(sprite_dma,sizeof sprite_dma));printf("INPUT demo=%u reads=%u/%u/%u/%u/%u active=%u/%u/%u/%u/%u\n",input_demo,input_reads[0],input_reads[1],input_reads[2],input_reads[3],input_reads[4],input_active_reads[0],input_active_reads[1],input_active_reads[2],input_active_reads[3],input_active_reads[4]);printf("Z80_ROM_WRITES_IGNORED=%u\n",zrom_ignored);printf("PALETTE_GAP_BYTES_IGNORED=%u\n",palette_gap_writes);if(!save_video(video_path))fputs("VIDEO_EXPORT_FAILED\n",stderr);if(!save_palette(palette_path))fputs("PALETTE_EXPORT_FAILED\n",stderr);exit(3);}
static void tick(uint32_t p){if(rg_bios_trace){
  if(p==0x26412u)fprintf(stderr,"BIOS_SPRITE_SUMS %02x%02x %02x%02x %02x%02x %02x%02x reads=%llu\n",ram[0x838],ram[0x839],ram[0x83a],ram[0x83b],ram[0x83c],ram[0x83d],ram[0x83e],ram[0x83f],rg_bios_sprite_reads);
  if(p==0x26182u)fprintf(stderr,"BIOS_TERRAIN_SUM %04x reads=%llu\n",d[0]&65535u,rg_bios_terrain_reads);
  if(p==0x23584u){static unsigned last=~0u;unsigned state=(ram[0x800]<<24)|(ram[0x801]<<16)|(ram[0x802]<<8)|ram[0x804];if(state!=last){last=state;fprintf(stderr,"BIOS_STATE frame=%u state=%08x\n",vblank_count,state);}}
 }if(eeprom.busy)ee_tick(&eeprom);pc=p;if(probe_enabled)probe_tick(p);if(replay_watch)watch_tick(p);if(replay_diag&&input_demo&&vblank_count>=12800&&p==0xae6&&a[0]<0x300000&&!(a[0]&1))replay_calls[a[0]/2]++;if(audio_boundary)stop("audio observation boundary: Z80 stalled");if((steps&1)==0)audio_tick();video_tick();if(steps>=(interactive_session?UINT64_MAX:(input_demo?(input_multi_period?4800000000ull:1200000000u):1000000000u)))stop("step budget");steps++;int first=p<sizeof rom && !visited[p/2];if(first){visited[p/2]=1;unique++;}if(p==0x25884&&!ee_check_seen++){printf("EEPROM_DIAGNOSTIC D0=%08x D5=%08x A3=%08x\n",d[0],d[5],a[3]);}if(first&&p==0x2b7ee&&!save_video(intro_video_path))fputs("INTRO_VIDEO_EXPORT_FAILED\n",stderr);if(first&&p==0x2adb0&& !save_video(checkpoint_video_path))fputs("CHECKPOINT_VIDEO_EXPORT_FAILED\n",stderr);if(first&&(p==0x772||p==0x259f2))printf("CHECKPOINT PC=%06x STEPS_BEFORE=%llu D0=%08x SR=%04x A0=%08x SP=%08x WRITES=%llu\n",p,steps-1,d[0],sr,a[0],a[7],writes);}
static int load_rom(const char *p){rg_bios_trace=getenv("RUNGUN_BIOS_TRACE")!=NULL;FILE *f=fopen(p,"rb"); if(!f)return 0;size_t n=fread(rom,1,sizeof rom,f);int extra=fgetc(f);fclose(f);return n==sizeof rom && extra==EOF;}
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
static uint8_t read_player(unsigned i){
#ifdef RG_LIVE
 if(rg_live_manual()){uint8_t v=rg_live_input(i);
 /* The original I/O screen requires P1+P2 START. A single PC pad can
    deliberately send the second START with its own START+B, in this screen only. */
 if(i==3u&&ram[0x800]==3u&&ram[0x801]==0u&&ram[0x802]==1u&&(rg_live_input(1)&0xa0u)==0u)v&=0x7fu;
 input_reads[i]++;if(v!=255)input_active_reads[i]++;return v;}
#endif
 uint8_t v=input_read(i,vblank_count);
 if(input_continue&&((vblank_count>=13800&&vblank_count<14000)||(input_multi_period&&vblank_count>=18000))&&v!=255&&(i==1||i==4))printf("CONTINUE_INPUT frame=%u port=%u value=%02x\n",vblank_count,i,v);
 return v;
}
/* V067: unmapped gaps before and after OBJ RAM. The reference board has no mapped device between OBJ RAM and
   the next sprite-control register (0x602000..0x63ffff). MAME uses a
   zero unmapped-read value. Keep all other unknown reads strict. */
static unsigned long long rg_gap_reads,rg_sound_open_reads;
static inline int rg_obj_gap_read(uint32_t addr){return (addr>=0x5c0020u&&addr<0x600000u)||(addr>=0x602000u&&addr<0x640000u);}
static uint32_t bus_read(uint32_t x,unsigned n){x&=0xffffff;reads++;if(n>1&&(x&1))stop("unaligned read");
 uint32_t v=0;for(unsigned i=0;i<n;i++){unsigned y=x+i;unsigned byte;
 if(y==0x480007){byte=0x8c|ee_status(&eeprom);
#ifdef RG_LIVE
 {unsigned service=rg_live_service();static unsigned prev_service=0;if(service)byte&=~8u;if(service!=prev_service){fprintf(stderr,"EEPROM_SERVICE input=%u pc=%06x frame=%u\n",service,pc,vblank_count);prev_service=service;}}
#endif
 dsw_reads++;if(dsw_reads<=8)printf("DSW PC=%06x VALUE=%02x\n",pc,byte);}
 else if(y>=0x480000&&y<0x480004){byte=read_player(y-0x480000);if(input_demo&&vblank_count>=4200&&byte!=255)printf("INPUT_FRAME %u PC=%06x PORT=%u VALUE=%02x\n",vblank_count,pc,y-0x480000,byte);}
 else if(y==0x480005)byte=read_player(4);
 else if(y==0x480004){byte=0x0c|((sys[8]&0x10 || !(vblank_count&1))?2:0);}
 else if(y>=0x580000&&y<0x580020){uint8_t v8;if(y&1)byte=0;else {if(!sl_main_read(&link,(y-0x580000)/2,&v8)){
  /* K054321: only offsets 8 and 10 have read handlers. The other
     offsets in this 32-byte window are open bus on the read side.
     MC68000 CLR.B performs a read before writing to the volume reset.
     Match the reference board's default zero unmapped-read value. */
  v8=0;
  if(rg_sound_open_reads++<16)fprintf(stderr,"SOUND_OPEN_READ PC=%06x ADDR=%06x SIZE=%u VALUE=00\n",pc,y,n);
  }byte=v8;main_sound_reads++;if(main_sound_reads<=8||last_sound_read!=byte||zfailed||pc==0x25e70)printf("MAIN_SOUND_READ PC=%06x ADDR=%06x VALUE=%02x Z80_STALLED=%d\n",pc,y,byte,zfailed);last_sound_read=byte;if(zfailed)audio_boundary=1;}}
 else if(y>=0x5c0000u&&y<0x5c0010u){
  if(!rg_bios_assets_ready&&!rg_bios_load())stop("missing graphics ROM for BIOS sprite test");
  byte=rg_bios_sprite_byte(rg_bios_sprites,objctrl,y-0x5c0000u);rg_bios_sprite_reads++;
 }
 else if(y>=0x400000u&&y<0x440000u){
  if(!rg_bios_assets_ready&&!rg_bios_load())stop("missing graphics ROM for BIOS terrain test");
  byte=rg_bios_terrain_byte(rg_bios_terrain,sys[13],y-0x400000u);rg_bios_terrain_reads++;
 }
 else if(rg_obj_gap_read(y)){byte=0;if(++rg_gap_reads<=16)printf("OBJ_GAP_READ PC=%06x ADDR=%06x SIZE=%u D1=%08x A6=%08x VALUE=00\n",pc,y,n,d[1],a[6]);}
 else {unsigned char *p=region(y,0);if(!p){printf("UNMODELLED_READ %06x %u\n",x,n);stop("unmodelled read");}byte=*p;}v=(v<<8)|byte;}if(probe_enabled)probe_read(x,n,v);return v;}
static void bus_write(uint32_t x,uint32_t v,unsigned n){x&=0xffffff;writes++;if(n>1&&(x&1))stop("unaligned write");
 if(x>=0x380000&&x<0x3a0000)ramwrites++;else {devicewrites++;if(devicewrites==81)puts("DEVICE trace capped at 80 entries; counters continue");if(devicewrites<=80)printf("DEVICE %06x %u %08x\n",x,n,v&mask(n));}
 if(probe_enabled)probe_write(x,n,v&mask(n));
 if(x==0x7c0000)return;
 if(x==0x540000||x==0x540001){if(x==0x540000){sl_irq(&link);if(zfailed)audio_boundary=1;}return;} /* watchdog and sound IRQ only observed */
 for(unsigned i=0;i<n;i++){unsigned y=x+i; if(y>=0x580000&&y<0x580020){if(!(y&1)){unsigned off=(y-0x580000)/2;uint8_t v8=(uint8_t)(v>>(8*(n-1-i)));if(off==1&&v8==0){unknown_sound_zero++;printf("SOUND_UNMAPPED_ZERO PC=%06x ADDR=%06x\n",pc,y);continue;}if(!sl_main_write(&link,off,v8)){fprintf(stderr,"SOUND_UNMODELLED_WRITE PC=%06x ADDR=%06x VALUE=%02x\n",pc,y,v8);stop("unmodelled sound write");}main_sound_writes++;printf("MAIN_SOUND_WRITE PC=%06x ADDR=%06x VALUE=%02x\n",pc,y,v8);}continue;}/* SCREEN CHECK draws a 48x32 grid starting at 74012c. The last row extends
    outside the 8 KiB text RAM window, where the board ignores writes.
    Only the two original grid-copy instructions may access this narrow gap. */
 if(y>=0x742000u&&y<0x742100u&&(pc==0x20633au||pc==0x206354u)){static unsigned count=0;if(!count++)fprintf(stderr,"BIOS_SCREEN_GAP_WRITE PC=%06x ADDR=%06x\n",pc,y);continue;}if(palette_gap(y)){if(palette_gap_writes++<16)printf("UNMAPPED_PALETTE_GAP PC=%06x ADDR=%06x BYTE=%02x\n",pc,y,(unsigned)(v>>(8*(n-1-i)))&255u);continue;}unsigned char *p=region(x+i,1);if(!p){printf("UNMODELLED_WRITE %06x %u\n",x,n);stop("unmodelled write");}*p=(unsigned char)(v>>(8*(n-1-i)));if(x+i==0x480008 && !(*p&4))irq5_pending=0;if(x+i==0x480009){bank=(*p>>7)&1u;if(!ee_pins(&eeprom,*p)){printf("EEPROM_UNMODELLED_COMMAND %03x\n",eeprom.acc);stop("EEPROM serial error");}}}
#ifdef RG_LIVE
 if(x>=0x600000u&&x<0x601000u)rg_trace_write(vblank_count+1,bank,x,n,pc,a[0],a[5]);
 /* Observe the original write of a projected crowd component's X word.
    No guest reads/writes or timing changes; read already mapped byte arrays. */
 if(pc==0xdac0u&&n==2&&x>=0x600006u&&x<0x601000u&&(x&15u)==6u){
  unsigned base=rg_crowd_be32(sprite[bank]+0x105c),obj=a[0];
  if(rg_crowd_source(base,obj)){
   unsigned camera=rg_crowd_be16(sprite[bank]+0x1400),factor=rg_crowd_be16(sprite[bank]+0x11d0),center=rg_crowd_be16(ram+obj-0x380000u+4),other;
   if(rg_crowd_other_x(camera,factor,center,v&65535u,&other))rg_crowd_write(vblank_count+1,bank,(x-0x600000u)/16u,v&65535u,other);
  }
 }
#endif
}
/* MOVEP accesses alternate byte lanes; no CCR changes. */
static inline void movep(unsigned reg,uint32_t addr,unsigned n,unsigned store){
 if(store){for(unsigned i=0;i<n;i++)bus_write(addr+2*i,(d[reg]>>(8*(n-1-i)))&255u,1);}
 else {uint32_t v=0;for(unsigned i=0;i<n;i++)v=(v<<8)|bus_read(addr+2*i,1);d[reg]=(d[reg]&~mask(n))|v;}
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
/* ABCD: X/C reflect decimal carry, Z is cumulative; N/V undefined, preserved. */
static inline uint32_t abcd_byte(uint32_t dst,uint32_t src){
 unsigned lo=(dst&15u)+(src&15u)+!!(sr&16u),hi=(dst&240u)+(src&240u);
 if(lo>9u)lo+=6u;
 unsigned result=hi+lo,carry=result>0x99u;
 if(carry)result+=0x60u;
 result&=255u;sr=(sr&~17u)|(carry?17u:0u);if(result)sr&=~4u;return result;
}
/* ABCD -(As),-(Ad): source is decremented/read first, then destination.
   Byte accesses via A7 move by two bytes to maintain stack alignment. */
static inline void abcd_predec(unsigned dst,unsigned src){
 a[src]-=src==7?2u:1u;
 uint32_t source=bus_read(a[src],1);
 a[dst]-=dst==7?2u:1u;
 uint32_t dest=bus_read(a[dst],1);
 bus_write(a[dst],abcd_byte(dest,source),1);
}
/* SBCD: valid packed decimal subtraction, X/C borrow, cumulative Z; N/V undefined. */
static inline uint32_t sbcd_byte(uint32_t dst,uint32_t src){
 int lo=(int)(dst&15u)-(int)(src&15u)-(int)!!(sr&16u);
 int full=(int)(dst&240u)-(int)(src&240u)+lo;
 unsigned borrow=full<0;
 if(lo<0)full-=6;
 if(borrow)full-=0x60;
 unsigned result=(unsigned)full&255u;
 sr=(sr&~17u)|(borrow?17u:0u);if(result)sr&=~4u;return result;
}
static inline void muldiv(unsigned reg,uint32_t source,unsigned divide){
 uint32_t v=source&65535u;
 if(!divide){d[reg]=(d[reg]&65535u)*v;nz(d[reg],4);return;}
 if(!v)stop("DIVU zero exception not modelled");
 uint32_t q=d[reg]/v,r=d[reg]%v;
 if(q>65535u){sr=(sr&~3u)|2u;return;} /* N,Z undefined on overflow: preserved */
 d[reg]=(r<<16)|q;nz(q,2);
}

static inline void require_supervisor(void){if(!(sr&0x2000))stop("privilege violation exception not modelled");}
static inline void move_usp(unsigned reg,unsigned from_usp){require_supervisor();if(from_usp)a[reg]=usp;else usp=a[reg];}
static inline uint32_t enter_irq5(uint32_t next){uint32_t old=sr;set_sr((old&~0x8700u)|0x2500u);a[7]-=4;bus_write(a[7],next,4);a[7]-=2;bus_write(a[7],old,2);irq5_count++;if(irq5_count<=4)printf("M68_IRQ_ENTER PC=%06x SR=%04x SP=%08x\n",next,old,a[7]);return bus_read(29*4,4);}
static inline uint32_t rte(void){require_supervisor();uint32_t old=bus_read(a[7],2),next=bus_read(a[7]+2,4);a[7]+=6;set_sr(old);return next;}

static inline void enter_trap(uint32_t next){uint32_t old=sr;set_sr((old&~0x8000u)|0x2000u);a[7]-=4;bus_write(a[7],next,4);a[7]-=2;bus_write(a[7],old,2);}

static inline void zrotate(unsigned reg,unsigned kind){uint8_t v=zget(reg),r;unsigned c;
 if(kind==0||kind==2||kind==4){c=v>>7;r=(uint8_t)((v<<1)|(kind==0?c:kind==2?(zf&1):0));}
 else {c=v&1;r=(uint8_t)((v>>1)|((kind==1?c:kind==3?(zf&1):kind==5?(v>>7):0)<<7));}
 zf=zsz(r)|(zpar(r)?4:0)|c;zset(reg,r);
}

static inline void muls_word(unsigned reg,uint32_t source){ int32_t x=(int32_t)(d[reg]&65535u),y=(int32_t)(source&65535u); if(x>=32768)x-=65536;if(y>=32768)y-=65536;d[reg]=(uint32_t)(x*y);nz(d[reg],4);}

/* EXT.W preserves the high word; EXT.L sign extends the low word. X unchanged. */
static inline void ext_signed(unsigned reg,unsigned n){uint32_t x=d[reg];if(n==2){uint32_t v=x&255u;if(v&128u)v|=0xff00u;d[reg]=(x&0xffff0000u)|v;}else{uint32_t v=x&65535u;d[reg]=v|((v&32768u)?0xffff0000u:0u);}nz(d[reg],n);}

/* Signed 68000 division: widen before division to handle INT32_MIN/-1 safely. */
static inline void divs_word(unsigned reg,uint32_t source){
 int64_t n=d[reg],v=source&65535u;
 if(n>=INT64_C(2147483648))n-=INT64_C(4294967296);
 if(v>=32768)v-=65536;
 if(!v)stop("DIVS zero exception not modelled");
 int64_t q=n/v,r=n%v;
 if(q < -32768 || q > 32767){sr=(sr&~3u)|2u;return;}
 d[reg]=((uint32_t)(uint16_t)r<<16)|(uint16_t)q;nz((uint16_t)q,2);
}
static inline void eor_mem(unsigned reg,uint32_t addr,unsigned n){uint32_t v=(bus_read(addr,n)^d[reg])&mask(n);bus_write(addr,v,n);nz(v,n);}
