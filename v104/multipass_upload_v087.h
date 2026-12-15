#ifndef RG_MULTIPASS_UPLOAD_V087_H
#define RG_MULTIPASS_UPLOAD_V087_H
#include <stddef.h>
#include <stdint.h>
#include "pixel_pack_v098.h"
/* dst may be write-combined or device-local mapped Vulkan memory.
 * Do not read it, even for alpha: read only ordinary CPU-side sources. */
static inline void rg_mp_upload_opaque(uint32_t *restrict dst, const uint8_t *restrict rgb, const uint32_t *restrict packed, size_t count) {
 if (packed) {
  for (size_t i=0;i<count;i++) dst[i]=packed[i]|UINT32_C(0xff000000);
 } else {
  rg_pack_pixels(dst,rgb,count,UINT32_C(0xff000000));
 }
}
#endif
