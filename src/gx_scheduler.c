/* Cooperative startup scheduler. Clock ratio 24:8 MHz, 4 estimated cycles/instruction.
   This first policy is not cycle-accurate and is reported as such. */
#ifdef __linux__
#define _POSIX_C_SOURCE 200809L
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "gx_board.h"
#include "dsp_runtime.h"
#ifdef GX_DESKTOP
#ifdef __linux__
#include "gx_linux.h"
#else
#include "gx_desktop.h"
#endif
#endif
static GXBoard board;
static FILE *dsp_trace;
static FILE *audio_diagnostic;
static uint64_t audio_diagnostic_frames,audio_nonzero_frames;
static double audio_peak;
static unsigned dsp_trace_variant=1;
static uint64_t dsp_trace_count,dsp_trace_limit=10000;
static void observe_dsp(const GXDSP *s){if(s->code_variant!=dsp_trace_variant||dsp_trace_count>=dsp_trace_limit)return;dsp_trace_count++;fprintf(dsp_trace,"STATE %08x %08x %08x %013" PRIx64 " %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x\n",s->pc,s->st0,s->st1,(uint64_t)s->macc&UINT64_C(0xfffffffffffff),s->aacc,s->ba0,s->ba1,s->ca,s->id,s->xba,s->xoa,s->xrd,s->xwr,s->creg);}
static unsigned last_read[2][8],last_write[2][8];
static void private_video_dump(GXBoard *b){const char *folder=getenv("GX_PRIVATE_VIDEO_STATE");if(!folder)return;char path[4096];snprintf(path,sizeof path,"%s/memory.bin",folder);FILE *f=fopen(path,"wb");if(f){fwrite(gx_main_memory(),1,0x1000000,f);fclose(f);}snprintf(path,sizeof path,"%s/tile_pages.bin",folder);f=fopen(path,"wb");if(f){fwrite(b->tiles.ram,1,sizeof b->tiles.ram,f);fclose(f);}snprintf(path,sizeof path,"%s/sprite_buffer.bin",folder);f=fopen(path,"wb");if(f){fwrite(b->video.sprite_buffer,1,sizeof b->video.sprite_buffer,f);fclose(f);}}
static void summary(GXBoard *b){
 printf("GX_COOPERATIVE main_pc=%08x sound_pc=%08x main_steps=%" PRIu64 " sound_steps=%" PRIu64 " releases=%" PRIu64 " resets=%" PRIu64 " mailbox_reads=%" PRIu64 "/%" PRIu64 " mailbox_writes=%" PRIu64 "/%" PRIu64 " pcm_reads=%" PRIu64 " pcm_writes=%" PRIu64 "\n",gx_main_pc(),gx_sound_pc(),gx_main_steps(),gx_sound_steps(),b->releases,b->resets,b->mailbox_reads[0],b->mailbox_reads[1],b->mailbox_writes[0],b->mailbox_writes[1],b->pcm_reads,b->pcm_writes);
 printf("GX_DSP_LOADER bytes=%" PRIu64 " program_words=%" PRIu64 " coeff_words=%" PRIu64 " st0=%06x st1=%06x control=%02x\n",b->dsp.bytes,b->dsp.program_words,b->dsp.coeff_words,b->dsp.st0,b->dsp.st1,b->dsp.control);
 printf("GX_DSP_NATIVE steps=%" PRIu64 " frames=%" PRIu64 " pc=%u idle=%u out=%06x/%06x/%06x/%06x\n",b->dsp.steps,b->dsp.frames,b->dsp.pc,b->dsp.idle,b->dsp.so[0],b->dsp.so[1],b->dsp.so[2],b->dsp.so[3]);
 printf("GX_TILE_RAM page=%u reads=%" PRIu64 " writes=%" PRIu64 " bank_changes=%" PRIu64 "\n",gx_tile_page(&b->tiles),b->tiles.reads,b->tiles.writes,b->tiles.bank_changes);
 printf("GX_PCM_TIMER transitions=%" PRIu64 " rises=%" PRIu64 "\n",b->pcm_timer[0].transitions,b->pcm_timer[0].rises);
 printf("GX_EEPROM commands=%" PRIu64 " reads=%" PRIu64 " writes=%" PRIu64 " blocked=%" PRIu64 "\n",b->eeprom.commands,b->eeprom.reads,b->eeprom.writes,b->eeprom.blocked);
 printf("GX_PROTECTION writes=%" PRIu64 " commands=%" PRIu64 " ram_copies=%" PRIu64 " sprite_words=%" PRIu64 " reference_noops=%" PRIu64 " opcode=%04x\n",b->protection.writes,b->protection.commands,b->protection.ram_copies,b->protection.sprite_words,b->protection.reference_noops,(unsigned)b->protection.opcode);
 printf("GX_VIDEO frames=%" PRIu64 " vblank=%" PRIu64 " DMA_started=%" PRIu64 " completed=%" PRIu64 " copied=%" PRIu64 " raster=%u/%u totals=%u/%u mask=%02x\n",b->video.frames,b->video.vblanks,b->video.dma_started,b->video.dma_completed,b->video.dma_copied,b->video.x,b->video.y,b->video.htotal,b->video.vtotal,b->irq_mask);
 printf("GX_IRQ main=%" PRIu64 " sound=%" PRIu64 " stop_waits=%" PRIu64 "/%" PRIu64 "\n",b->irq_delivered[0],b->irq_delivered[1],b->stop_waits[0],b->stop_waits[1]);
 printf("GX_PCM_SERIAL frames=%" PRIu64 " active_chip_frames=%" PRIu64 " nonzero_DSP_inputs=%" PRIu64 " ends=%" PRIu64 " loops=%" PRIu64 " steps8=%" PRIu64 " steps16=%" PRIu64 " steps_dpcm=%" PRIu64 "\n",b->pcm_serial.frames,b->pcm_serial.active_frames,b->pcm_serial.nonzero_inputs,b->pcm_serial.ends,b->pcm_serial.loops,b->pcm_serial.steps8,b->pcm_serial.steps16,b->pcm_serial.steps_dpcm);
 printf("GX_AUDIO_DIAGNOSTIC nonzero_frames=%" PRIu64 " peak=%.9g captured_float_frames=%" PRIu64 " Windows_playback=0\n",audio_nonzero_frames,audio_peak,audio_diagnostic_frames);
}
_Noreturn void gx_board_abort(GXBoard *b,unsigned cpu,uint32_t pc,const char *reason){
 printf("GX_BOARD_STOP cpu=%s pc=%08x reason=%s\n",cpu?"sound":"main",pc,reason);summary(b);
 private_video_dump(b);
 if(audio_diagnostic){fclose(audio_diagnostic);audio_diagnostic=NULL;}
 const char *path=getenv("GX_DSP_PRIVATE_DUMP");
 if(path){FILE *f=fopen(path,"wb");if(f){size_t n=fwrite(b->dsp.program,4,256,f);if(fclose(f)||n!=256)fputs("GX_PRIVATE_DUMP_FAILED\n",stderr);}}
 path=getenv("GX_EEPROM_PRIVATE_DUMP");if(path){FILE *f=fopen(path,"wb");if(f){for(unsigned i=0;i<64;i++){fputc(b->eeprom.words[i]>>8,f);fputc(b->eeprom.words[i]&255,f);}if(fclose(f))fputs("GX_EEPROM_DUMP_FAILED\n",stderr);}}
 path=getenv("GX_PCM_PRIVATE_DUMP");if(path){FILE *f=fopen(path,"wb");if(f){size_t got=fwrite(b->pcm,1,sizeof b->pcm,f);if(fclose(f)||got!=sizeof b->pcm)fputs("GX_PCM_DUMP_FAILED\n",stderr);}}
 exit(3);
}
void gx_board_mail_log(GXBoard *b,unsigned cpu,unsigned write,unsigned reg,unsigned value){
#ifdef GX_DESKTOP
 (void)b;(void)cpu;(void)write;(void)reg;(void)value;return;
#endif
 unsigned *last=write?&last_write[cpu][reg&7]:&last_read[cpu][reg&7];
 if(*last!=value||write){printf("GX_MAIL cpu=%s access=%c reg=%u value=%02x tick=%" PRIu64 " main_pc=%08x sound_pc=%08x\n",cpu?"sound":"main",write?'W':'R',reg,value,b->ticks,gx_main_pc(),gx_sound_pc());*last=value;}
}
int main(int argc,char **argv){
#ifdef GX_DESKTOP
 char *defaults[]={"native","private/main_image.bin","private/sound_padded.bin","private/samples.bin","18446744073709551615","private/graphics"};
#ifdef __linux__
 if(argc==1){argv=defaults;argc=6;}
#else
 if(argc==1){char root[4096];GetModuleFileNameA(NULL,root,sizeof root);char *end=strrchr(root,'\\');if(end)*end=0;end=strrchr(root,'\\');if(end)*end=0;SetCurrentDirectoryA(root);if(GetConsoleWindow()){_mkdir("diagnostics");freopen("diagnostics/native_direct.log","w",stdout);freopen("diagnostics/native_direct_errors.log","w",stderr);setvbuf(stdout,NULL,_IOLBF,0);}argv=defaults;argc=6;}
#endif
#endif
 if(argc<4){fputs("Native GX cooperative CPU probe; not yet playable. Main image, sound image, sample image required.\n",stderr);return 2;}
 gx_ee_init(&board.eeprom);gx_dsp_init(&board.dsp);board.dsw=0xfeffff00u;board.inputs=board.service=0xffffffffu;board.rdport_status=0xfc;
 gx_type4_init(&board.protection);
 gx_video_init(&board.video);
 gx_pcm_serial_init(&board.pcm_serial);
#ifdef GX_DESKTOP
 if(!gx_desktop_open(&board,argc>5?argv[5]:"private/graphics"))return 2;
#endif
 const char *ad=getenv("GX_AUDIO_PRIVATE_FLOAT");if(ad){audio_diagnostic=fopen(ad,"wb");if(!audio_diagnostic)return 2;}
 const char *dt=getenv("GX_DSP_TRACE");if(dt){dsp_trace=fopen(dt,"w");if(!dsp_trace)return 2;board.dsp.observe=observe_dsp;const char *v=getenv("GX_DSP_TRACE_VARIANT"),*l=getenv("GX_DSP_TRACE_LIMIT");if(v)dsp_trace_variant=(unsigned)strtoul(v,NULL,0);if(l)dsp_trace_limit=strtoull(l,NULL,0);}
 FILE *f=fopen(argv[3],"rb");if(!f)return 2;size_t n=fread(board.samples,1,sizeof board.samples,f);int c=fgetc(f);fclose(f);if(n!=sizeof board.samples||c!=EOF)return 2;
 if(!gx_main_init(&board,argv[1])||!gx_sound_init(&board,argv[2]))return 2;
 memset(last_read,0xff,sizeof last_read);memset(last_write,0xff,sizeof last_write);
 uint64_t limit=argc>4?strtoull(argv[4],NULL,0):10000000;unsigned generation=0;int64_t sound_credit=0;unsigned auto_play=getenv("GX_AUTOPLAY")!=NULL;unsigned test_selection=getenv("GX_TEST_SELECTION")!=NULL;
 puts("GX_COOPERATIVE_BEGIN native=1 interpreter=0 jit=0 timing=main_estimated_4_cycles_sound_68000_base_cycles clock_ratio=24MHz:8MHz");
 for(board.ticks=0;board.ticks<limit;board.ticks++){
  if(auto_play&&!(board.ticks%100000)){unsigned frame=(unsigned)board.video.frames;board.dsw|=0x100u;board.inputs=0xffffffffu;if((frame>=2200&&frame<2210)||(frame>=2240&&frame<2250)||(frame>=2280&&frame<2290))board.dsw&=~0x100u;if(frame>=2400&&frame<2410)board.inputs&=~0x80000000u;if(frame>=2500&&frame<(test_selection?2600u:3200u)&&frame%60<10)board.inputs&=~0x10000000u;if(test_selection&&frame>=3000&&frame<3010)board.inputs&=~0x08000000u;}

#ifdef GX_DESKTOP
  if(!(board.ticks%8192)&&!gx_desktop_poll(&board))break;
#endif
  gx_main_step();
  uint64_t previous_frame=board.video.frames;
  gx_main_video_tick();
#ifdef GX_DESKTOP
  if(board.video.frames!=previous_frame)gx_desktop_frame(&board);
#else
  (void)previous_frame;
#endif
  gx_ee_clock(&board.eeprom);
  for(unsigned chip=0;chip<2;chip++)if(gx_pcm_timer_tick(&board.pcm_timer[chip],board.pcm[chip].reg[0x227],board.pcm[chip].reg[0x22f])&&chip==0&&(board.dsp.control&1))board.sound_irq=2;
  if(board.sound_enabled){
   if(generation!=board.sound_generation){if(generation)gx_sound_reset();generation=board.sound_generation;sound_credit=0;}
   sound_credit+=4;
   if(sound_credit>=0){gx_sound_step();sound_credit-=3*(int64_t)gx_sound_cycles();}
  }
  /* 6M estimated main instructions/s, 48k serial frames/s, 12M DSP steps/s.
     PCM synthesis precedes the DSP serial input latch. CPU timing remains
     approximate; this is not a full stream scheduler equivalence claim. */
  if((board.ticks%125)==0){
   float dry[4],speaker[2];
   if(!gx_pcm_serial_frame(&board.pcm_serial,board.pcm,board.samples,sizeof board.samples,&board.dsp,dry))gx_board_abort(&board,1,gx_sound_pc(),"unsupported PCM sample format or missing sample data");
   gx_pcm_speaker(dry,&board.dsp,speaker);
#ifdef GX_DESKTOP
   gx_desktop_audio(speaker);
#endif
   if(speaker[0]||speaker[1])audio_nonzero_frames++;
   for(unsigned i=0;i<2;i++)if(fabs(speaker[i])>audio_peak)audio_peak=fabs(speaker[i]);
   if(audio_diagnostic&&board.pcm_serial.nonzero_inputs&&audio_diagnostic_frames<48000){if(fwrite(speaker,sizeof(float),2,audio_diagnostic)!=2)gx_board_abort(&board,1,gx_sound_pc(),"private audio diagnostic write failed");audio_diagnostic_frames++;}
   gx_dsp_sync(&board.dsp);
  }
  for(unsigned i=0;i<2;i++){
   int code=gx_dsp_native_step(&board.dsp);
   if(code<0)gx_board_abort(&board,1,gx_sound_pc(),code==-2?"DSP program changed: static translation mismatch":"native DSP execution error");
  }
 }
#ifdef GX_DESKTOP
 gx_desktop_close(&board);
#endif
 summary(&board);private_video_dump(&board);if(dsp_trace)fclose(dsp_trace);if(audio_diagnostic)fclose(audio_diagnostic);puts("GX_COOPERATIVE_BUDGET completed; this is not gameplay validation");return 0;
}
