#ifndef RNG_SOUND_LINK_H
#define RNG_SOUND_LINK_H
#include <stdint.h>
/* Register-level model of the K054321. No audio output or CPU scheduling. */
typedef struct { uint8_t command[2], response, active, volume, irq_pending, bank, control; unsigned requests, replies; } SoundLink;
static inline int sl_main_write(SoundLink *s, unsigned offset, uint8_t v) {
 switch(offset) { case 0:s->active=v;break; case 2:s->volume=0;break; case 3:if(v&&s->volume<64)s->volume++;break; case 4:break; case 6:case 7:s->command[offset-6]=v;break; default:return 0; } return 1;
}
static inline int sl_main_read(const SoundLink *s,unsigned offset,uint8_t *v) {
 if(offset==8){*v=0;return 1;} /* MAME's documented busy-register approximation */
 if(offset==10){*v=s->response;return 1;} return 0;
}
static inline int sl_z_read(const SoundLink *s,unsigned offset,uint8_t *v){if(offset<2||offset>3)return 0;*v=s->command[offset-2];return 1;}
static inline int sl_z_write(SoundLink *s,unsigned offset,uint8_t v){if(offset)return 0;s->response=v;s->replies++;return 1;}
static inline void sl_irq(SoundLink *s){s->irq_pending=1;s->requests++;}
static inline void sl_control(SoundLink *s,uint8_t v){s->control=v;s->bank=v&7;}
#endif
