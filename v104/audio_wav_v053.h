#ifndef RG_AUDIO_WAV_V053_H
#define RG_AUDIO_WAV_V053_H
#include "pcm_progress_v053.h"
#include <stdio.h>
#include <stdlib.h>
#define RG_WAV_RATE 48000u
static FILE *rg_wav_file;
static RGMix rg_wav_mix;
static uint32_t rg_wav_frames,rg_wav_limit;
static uint64_t rg_wav_nonzero;
static int rg_wav_error;
static inline void rg_wav_u16(FILE *f,uint32_t x){fputc(x&255,f);fputc((x>>8)&255,f);}
static inline void rg_wav_u32(FILE *f,uint32_t x){rg_wav_u16(f,x);rg_wav_u16(f,x>>16);}
static void rg_wav_close(void){if(!rg_wav_file)return;FILE *f=rg_wav_file;rg_wav_file=NULL;uint32_t bytes=rg_wav_frames*4u;if(fseek(f,4,SEEK_SET))rg_wav_error=1;else rg_wav_u32(f,36+bytes);if(fseek(f,40,SEEK_SET))rg_wav_error=1;else rg_wav_u32(f,bytes);if(ferror(f))rg_wav_error=1;if(fclose(f))rg_wav_error=1;fprintf(stderr,"WAV_RESULT frames=%u nonzero=%llu voices8=%llu voices16=%llu dpcm_voices=%llu dpcm_steps=%llu clipped=%llu reverb_sent=%llu reverb_returned=%llu error=%d\n",rg_wav_frames,(unsigned long long)rg_wav_nonzero,(unsigned long long)rg_wav_mix.voices8,(unsigned long long)rg_wav_mix.voices16,(unsigned long long)rg_wav_mix.voices_dpcm,(unsigned long long)rg_wav_mix.dpcm_steps,(unsigned long long)rg_wav_mix.clipped,(unsigned long long)rg_wav_mix.reverb_sent,(unsigned long long)rg_wav_mix.reverb_returned,rg_wav_error);}
static void rg_wav_init(void){const char *path=getenv("RUNGUN_WAV");if(!path||!*path)return;const char *s=getenv("RUNGUN_WAV_SECONDS");char *end=NULL;unsigned long sec=s?strtoul(s,&end,10):60;if((s&&(!end||*end))||sec<1||sec>600){fputs("WAV invalid seconds (1-600)\n",stderr);return;}rg_wav_file=fopen(path,"wb");if(!rg_wav_file){perror("WAV open");return;}rg_wav_limit=(uint32_t)sec*RG_WAV_RATE;atexit(rg_wav_close);FILE *f=rg_wav_file;fwrite("RIFF",1,4,f);rg_wav_u32(f,36);fwrite("WAVEfmt ",1,8,f);rg_wav_u32(f,16);rg_wav_u16(f,1);rg_wav_u16(f,2);rg_wav_u32(f,RG_WAV_RATE);rg_wav_u32(f,RG_WAV_RATE*4u);rg_wav_u16(f,4);rg_wav_u16(f,16);fwrite("data",1,4,f);rg_wav_u32(f,0);if(ferror(f)){rg_wav_error=1;rg_wav_close();}}
static inline void rg_wav_sample(const int16_t stereo[2]){if(!rg_wav_file)return;rg_wav_u16(rg_wav_file,(uint16_t)stereo[0]);rg_wav_u16(rg_wav_file,(uint16_t)stereo[1]);if(ferror(rg_wav_file)){rg_wav_error=1;rg_wav_close();return;}rg_wav_frames++;if(stereo[0]||stereo[1])rg_wav_nonzero++;if(rg_wav_frames>=rg_wav_limit)rg_wav_close();}
#endif
