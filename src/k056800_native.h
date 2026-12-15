/* Konami MIRAC mailbox. Derived from MAME 0.289 k056800.cpp (BSD-3-Clause).
   Reference copyright: Ville Linde, MAMEdev and contributors.
*/
#ifndef GX_K056800_NATIVE_H
#define GX_K056800_NATIVE_H
#include <stdint.h>
#include <string.h>
typedef struct {uint8_t host[4],sound[2];unsigned pending,enabled;} GXMirac;
static inline void gx_mirac_reset(GXMirac *m){memset(m,0,sizeof *m);}
static inline uint8_t gx_mirac_host_read(GXMirac *m,unsigned r){return (r&7)<2?m->sound[r&7]:0;}
static inline uint8_t gx_mirac_sound_read(GXMirac *m,unsigned r){return (r&7)<4?m->host[r&7]:0;}
static inline void gx_mirac_host_write(GXMirac *m,unsigned r,uint8_t v){r&=7;if(r<4)m->host[r]=v;else if(r==7&&m->enabled)m->pending=1;}
static inline void gx_mirac_sound_write(GXMirac *m,unsigned r,uint8_t v){r&=7;if(r<2)m->sound[r]=v;else if(r==4){m->enabled=v&1;if(!m->enabled)m->pending=0;}}
#endif
