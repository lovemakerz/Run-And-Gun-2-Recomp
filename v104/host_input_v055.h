#ifndef RG_HOST_INPUT_V055_H
#define RG_HOST_INPUT_V055_H
#include <stdint.h>
static inline unsigned rg_host_directions(unsigned left,unsigned right,unsigned up,unsigned down){return (!!left)|((!!right)<<1)|((!!up)<<2)|((!!down)<<3);}
#endif
