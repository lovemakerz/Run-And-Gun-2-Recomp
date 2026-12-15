#ifndef RG_LIVE_V050_H
#define RG_LIVE_V050_H
#include "renderer_v029.h"
int rg_live_init(void);
int rg_live_enabled(void);
int rg_live_manual(void);
int rg_live_frame(const uint8_t *state,size_t size,unsigned frame);
uint8_t rg_live_input(unsigned index);
#endif
