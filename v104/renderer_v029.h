#ifndef RUNGUN_RENDERER_V029_H
#define RUNGUN_RENDERER_V029_H
#include <stdint.h>
#include <stddef.h>
/* Exact port of the experimental V012 snapshot compositor, not a hardware-accurate renderer.
   Buffers: snapshot 157794 bytes (see RG_FRAME_BYTES), terrain 2 MiB,
   sprites 8 MiB interleaved as graphics_v011.sprite_rom, text 128 KiB, RGB 416*224*3.
   No heap allocation or file I/O in render function. */
#define RG_W 416
#define RG_H 224
#define RG_PIXELS (RG_W*RG_H)
#define RG_PREFIX (5+0x1000+0x4000+0x1000)
#define RG_FRAME_BYTES (RG_PREFIX+5+0x20000+0x800+32+32+16+8)
int rg_render(const uint8_t *state,size_t size,const uint8_t *terrain,const uint8_t *sprites,const uint8_t *text,uint8_t *rgb);
#endif
