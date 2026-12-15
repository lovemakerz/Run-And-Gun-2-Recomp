#ifndef GX_BOARD_H
#define GX_BOARD_H
#include <stdint.h>
#include <stddef.h>
#include "k056800_native.h"
#include "eeprom93c46.h"
#include "tms57002_loader.h"
#include "gx_tilemem.h"
#include "gx_pcm_timer.h"
#include "gx_type4.h"
#include "gx_video_clock.h"
#include "../v104/pcm_v006.h"
#include "gx_pcm_serial.h"
typedef struct {
 GXMirac mailbox;
 GX93C46 eeprom;
 GXDSP dsp;
 GXTileMem tiles;
 GXType4 protection;
 GXVideoClock video;
 uint32_t dsw,inputs,service;
 uint8_t rdport_status;
 PCM pcm[2];
 GXPCMSerial pcm_serial;
 GXPcmTimer pcm_timer[2];
 uint8_t samples[0x400000];
 unsigned sound_enabled,sound_generation,main_irq_pending,sound_irq,irq_mask;
 uint64_t ticks,mailbox_reads[2],mailbox_writes[2],releases,resets,pcm_reads,pcm_writes;
 uint64_t irq_delivered[2],stop_waits[2];
} GXBoard;
int gx_main_init(GXBoard *,const char *);
int gx_sound_init(GXBoard *,const char *);
void gx_main_step(void);
void gx_main_video_tick(void);
const uint8_t *gx_main_memory(void);
void gx_sound_step(void);
void gx_sound_reset(void);
unsigned gx_sound_cycles(void);
uint32_t gx_main_pc(void);
uint32_t gx_sound_pc(void);
uint64_t gx_main_steps(void);
uint64_t gx_sound_steps(void);
_Noreturn void gx_board_abort(GXBoard *,unsigned,uint32_t,const char *);
void gx_board_mail_log(GXBoard *,unsigned,unsigned,unsigned,unsigned);
#endif
