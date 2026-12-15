#ifndef RG_RESOLUTION_V077_H
#define RG_RESOLUTION_V077_H
#define RG_HD_MAX_SCALE 3u
#define RG_HD_MAX_PIXELS (RG_WIDE_PIXELS*RG_HD_MAX_SCALE*RG_HD_MAX_SCALE)
static inline unsigned rg_valid_resolution(unsigned n){return n<1?1:n>RG_HD_MAX_SCALE?RG_HD_MAX_SCALE:n;}
#endif
