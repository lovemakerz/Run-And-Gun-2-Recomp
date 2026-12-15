#ifndef RG_WIDE_V065_H
#define RG_WIDE_V065_H
#include "renderer_wide_v061.h"
/* Extend only the solid original outer-floor tile into contiguous empty or outside-map margin pixels. */
int rg_render_wide_v065(const uint8_t*,size_t,const uint8_t*,const uint8_t*,const uint8_t*,uint8_t*,unsigned,unsigned*);
#endif
