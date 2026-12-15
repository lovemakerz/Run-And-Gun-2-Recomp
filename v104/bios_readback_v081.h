#ifndef RG_BIOS_READBACK_V081_H
#define RG_BIOS_READBACK_V081_H
#include <stdint.h>
/* RNG 4bpp sprite ROM: four interleaved 16-bit lanes. K055673 readback
   selects the upper two words first; the underlying words are little endian.
   See MAME rungun_map and k055673_rom_word_r. The populated ROM is 8 MiB. */
static inline uint8_t rg_bios_sprite_byte(const uint8_t *rom,const uint8_t *regs,unsigned offset){
 unsigned addr=((unsigned)regs[6]<<16)|((unsigned)regs[7]<<8)|regs[4];
 unsigned word=(addr&~3u)+((offset&8u)?0u:2u)+((offset>>1)&3u);
 /* Local sprites.bin stores A11,A08,A09,A10 in renderer order.
    BIOS socket order is A09,A11,A10,A08 (verified against its four
    independent checksum constants at 0x36ba4..0x36bc2). */
 static const uint8_t socket_lane[4]={2,0,3,1};
 word=(word&~3u)+socket_lane[word&3u];
 return rom[((word*2u)+((offset&1u)^1u))&0x7fffffu];
}
/* K053936 readback: low byte of each word, 16 banks of 128 KiB. */
static inline uint8_t rg_bios_terrain_byte(const uint8_t *rom,uint8_t sys13,unsigned offset){
 if(!(offset&1u))return 0;
 return rom[((unsigned)(sys13>>4)<<17)+(offset>>1)];
}
#endif
