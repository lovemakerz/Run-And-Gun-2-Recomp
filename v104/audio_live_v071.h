#ifndef RG_AUDIO_LIVE_V071_H
#define RG_AUDIO_LIVE_V071_H
/* Non-blocking, bounded host output. The host cannot alter emulated state. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define RG_AUDIO_CHUNK 512u
static int rg_audio_enabled;
static unsigned rg_audio_volume=100;
void rg_audio_host_volume(unsigned v){rg_audio_volume=v>100?100:v;}
#define RG_AUDIO_CAPACITY 8192u
static int16_t rg_audio_buffer[RG_AUDIO_CAPACITY*2];
static unsigned rg_audio_fill;
static uint64_t rg_audio_sent,rg_audio_dropped,rg_audio_shutdown,rg_audio_partial,rg_audio_backpressure;
static unsigned rg_audio_peak;
#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#include "audio_prefill_v055.h"
static RGPrefill rg_prefill;
#define RG_AUDIO_SLOTS 16u
static HWAVEOUT rg_wave;
static WAVEHDR rg_hdr[RG_AUDIO_SLOTS];
static int16_t rg_slots[RG_AUDIO_SLOTS][RG_AUDIO_CHUNK*2];
static unsigned rg_prepared;
static unsigned rg_audio_target=8;
void rg_audio_host_buffer(unsigned mode){rg_audio_target=mode==0?4:mode==2?12:8;rg_prefill.threshold=rg_audio_target*RG_AUDIO_CHUNK;}
static void rg_audio_backend_close(void){if(!rg_wave)return;waveOutReset(rg_wave);for(unsigned i=0;i<rg_prepared;i++)waveOutUnprepareHeader(rg_wave,&rg_hdr[i],sizeof rg_hdr[i]);waveOutClose(rg_wave);rg_wave=NULL;rg_prepared=0;}
static int rg_audio_backend_open(void){WAVEFORMATEX f={WAVE_FORMAT_PCM,2,48000,192000,4,16,0};if(waveOutOpen(&rg_wave,WAVE_MAPPER,&f,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){rg_wave=NULL;return 0;}for(unsigned i=0;i<RG_AUDIO_SLOTS;i++){rg_hdr[i].lpData=(LPSTR)rg_slots[i];rg_hdr[i].dwBufferLength=sizeof rg_slots[i];if(waveOutPrepareHeader(rg_wave,&rg_hdr[i],sizeof rg_hdr[i])!=MMSYSERR_NOERROR){rg_audio_backend_close();return 0;}rg_prepared++;}return 1;}
static unsigned rg_audio_queued(void){unsigned n=0;for(unsigned i=0;i<rg_prepared;i++)n+=!!(rg_hdr[i].dwFlags&WHDR_INQUEUE);return n;}
static unsigned rg_audio_backend_submit(const int16_t *p){if(rg_audio_queued()>=rg_audio_target)return 0;for(unsigned i=0;i<rg_prepared;i++){if(!(rg_hdr[i].dwFlags&WHDR_INQUEUE)){memcpy(rg_slots[i],p,sizeof rg_slots[i]);return waveOutWrite(rg_wave,&rg_hdr[i],sizeof rg_hdr[i])==MMSYSERR_NOERROR?RG_AUDIO_CHUNK:0;}}return 0;}
#else
#include <dlfcn.h>
#include <errno.h>
/* ALSA's stable C ABI; loaded optionally, no development headers required.
 * PCM playback=0, NONBLOCK=1, S16_LE=2, RW_INTERLEAVED=3. */
typedef struct _snd_pcm snd_pcm_t;
static void *rg_alsa;
static snd_pcm_t *rg_device;
static int (*rg_pcm_open)(snd_pcm_t **,const char *,int,int);
static int (*rg_pcm_params)(snd_pcm_t *,int,int,unsigned,unsigned,int,unsigned);
static long (*rg_pcm_writei)(snd_pcm_t *,const void *,unsigned long);
static int (*rg_pcm_prepare)(snd_pcm_t *);
static int (*rg_pcm_close)(snd_pcm_t *);
static int (*rg_config_free)(void);
static void rg_audio_backend_close(void){if(rg_device){rg_pcm_close(rg_device);rg_device=NULL;}if(rg_alsa){if(rg_config_free)rg_config_free();dlclose(rg_alsa);rg_alsa=NULL;rg_config_free=NULL;}}
static int rg_audio_backend_open(void){rg_alsa=dlopen("libasound.so.2",RTLD_NOW|RTLD_LOCAL);if(!rg_alsa)return 0;
#define RG_SYM(ptr,name) do{*(void **)(&(ptr))=dlsym(rg_alsa,name);if(!(ptr)){rg_audio_backend_close();return 0;}}while(0)
 RG_SYM(rg_pcm_open,"snd_pcm_open");RG_SYM(rg_pcm_params,"snd_pcm_set_params");RG_SYM(rg_pcm_writei,"snd_pcm_writei");RG_SYM(rg_pcm_prepare,"snd_pcm_prepare");RG_SYM(rg_pcm_close,"snd_pcm_close");RG_SYM(rg_config_free,"snd_config_update_free_global");
#undef RG_SYM
 const char *dev=getenv("RUNGUN_AUDIO_DEVICE");if(rg_pcm_open(&rg_device,dev&&*dev?dev:"default",0,1)<0){rg_device=NULL;rg_audio_backend_close();return 0;}if(rg_pcm_params(rg_device,2,3,2,48000,1,100000)<0){rg_audio_backend_close();return 0;}return 1;}
static unsigned rg_audio_backend_submit(const int16_t *p){long n=rg_pcm_writei(rg_device,p,RG_AUDIO_CHUNK);if(n==-EPIPE){if(rg_pcm_prepare(rg_device)>=0)n=rg_pcm_writei(rg_device,p,RG_AUDIO_CHUNK);}return n>0?(unsigned)n:0;}
#endif
/* Keep short writes in order; retry from the main host wait, never block CPU. */
static inline void rg_audio_pump(void){
 if(!rg_audio_enabled)return;
#ifdef _WIN32
 if(!rg_prefill_ready(&rg_prefill,rg_audio_queued(),rg_audio_fill))return;
#endif
 while(rg_audio_fill>=RG_AUDIO_CHUNK){unsigned n=rg_audio_backend_submit(rg_audio_buffer);if(n>RG_AUDIO_CHUNK)n=RG_AUDIO_CHUNK;if(!n){rg_audio_backpressure++;break;}
#ifdef _WIN32
 rg_prefill_submitted(&rg_prefill);
#endif
 if(n<RG_AUDIO_CHUNK){rg_audio_partial++;}rg_audio_sent+=n;rg_audio_fill-=n;memmove(rg_audio_buffer,rg_audio_buffer+2*n,rg_audio_fill*2*sizeof(int16_t));if(n<RG_AUDIO_CHUNK)break;}
}
void rg_audio_host_pump(void){rg_audio_pump();}
void rg_audio_host_pause(int paused){
#ifdef _WIN32
 if(rg_wave){if(paused)waveOutPause(rg_wave);else waveOutRestart(rg_wave);}
#else
 (void)paused;
#endif
}
#ifndef _WIN32
void rg_audio_host_buffer(unsigned mode){(void)mode;}
#endif
static void rg_audio_live_close(void){if(!rg_audio_enabled)return;rg_audio_pump();rg_audio_enabled=0;rg_audio_shutdown=rg_audio_fill;rg_audio_fill=0;rg_audio_backend_close();
#ifdef _WIN32
 fprintf(stderr,"LIVE_AUDIO_UNDERRUNS %llu\n",(unsigned long long)rg_prefill.underruns);
#endif
 fprintf(stderr,"LIVE_AUDIO_RESULT sent=%llu dropped=%llu shutdown=%llu partial=%llu backpressure=%llu peak=%u\n",(unsigned long long)rg_audio_sent,(unsigned long long)rg_audio_dropped,(unsigned long long)rg_audio_shutdown,(unsigned long long)rg_audio_partial,(unsigned long long)rg_audio_backpressure,rg_audio_peak);}
static void rg_audio_live_init(void){const char *v=getenv("RUNGUN_AUDIO_LIVE");if(!v||strcmp(v,"1"))return;if(!rg_audio_backend_open()){fputs("LIVE_AUDIO unavailable; continuing without speaker output\n",stderr);return;}const char *buf=getenv("RUNGUN_AUDIO_BUFFER");rg_audio_host_buffer(buf?(unsigned)atoi(buf):1);rg_audio_enabled=1;atexit(rg_audio_live_close);fputs("LIVE_AUDIO opened 48000 Hz stereo\n",stderr);}
static inline int rg_audio_live_active(void){return rg_audio_enabled;}
static inline void rg_audio_live_sample(const int16_t p[2]){if(!rg_audio_enabled)return;if(rg_audio_fill==RG_AUDIO_CAPACITY){rg_audio_pump();if(rg_audio_fill==RG_AUDIO_CAPACITY){rg_audio_dropped++;return;}}rg_audio_buffer[rg_audio_fill*2]=(int16_t)((int32_t)p[0]*(int32_t)rg_audio_volume/100);rg_audio_buffer[rg_audio_fill*2+1]=(int16_t)((int32_t)p[1]*(int32_t)rg_audio_volume/100);rg_audio_fill++;if(rg_audio_fill>rg_audio_peak)rg_audio_peak=rg_audio_fill;if(rg_audio_fill%RG_AUDIO_CHUNK==0)rg_audio_pump();}
#endif
