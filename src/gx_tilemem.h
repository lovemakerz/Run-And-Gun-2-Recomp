/* K056832 reference copyright David Haywood, BSD-3-Clause.
   CPU-facing K056832 RAM pages only. No tile renderer or ROM readback.
   From inspected MAME k054156_k054157_k056832.cpp, BSD-3-Clause. */
#ifndef GX_TILEMEM_H
#define GX_TILEMEM_H
#include <stdint.h>
typedef struct {uint8_t regs[0x40],ram[17][0x2000];uint64_t reads,writes,bank_changes;} GXTileMem;
static inline unsigned gx_tile_page(const GXTileMem *s){unsigned bank=s->regs[0x33];return (s->regs[1]&2)?16:((bank>>1)&12)|(bank&3);}
static inline void gx_tile_reg(GXTileMem *s,unsigned offset,uint8_t v){unsigned old=gx_tile_page(s);s->regs[offset&63]=v;if(old!=gx_tile_page(s))s->bank_changes++;}
static inline uint8_t gx_tile_read(GXTileMem *s,unsigned address){s->reads++;return s->ram[gx_tile_page(s)][address&0x1fff];}
static inline void gx_tile_write(GXTileMem *s,unsigned address,uint8_t v){s->writes++;s->ram[gx_tile_page(s)][address&0x1fff]=v;}
#endif
