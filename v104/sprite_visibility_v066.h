#ifndef RG_SPRITE_VISIBILITY_V066_H
#define RG_SPRITE_VISIBILITY_V066_H
#include "sprite_visibility_v065.h"
/* Multipart scenery is rejected by its anchor before component offsets are
 * applied. Keep the two actor comparisons intact, as widening them gave
 * no visible improvement in the recorded V065 route. Only widen the eight
 * verified scenery comparisons by 64 pixels beyond V065. */
static inline unsigned rg_sprite_bound_v066(unsigned site,unsigned old,unsigned enabled,unsigned scenery_margin,unsigned multipart){
 unsigned base=rg_sprite_bound_v065(site,old,enabled,scenery_margin);
 if(!enabled||!scenery_margin||!multipart)return base;
 switch(site){
 case 0xd61e:case 0xd772:case 0xd906:case 0xda44:return old==0xff41u?0xfe81u:base;
 case 0xd62e:case 0xd782:case 0xd916:case 0xda54:return old==0xbfu?0x17fu:base;
 default:return base;
 }
}
#endif
