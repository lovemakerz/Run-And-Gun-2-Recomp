#ifndef RG_SPRITE_VISIBILITY_V065_H
#define RG_SPRITE_VISIBILITY_V065_H
#include "sprite_visibility_v063.h"
/* Wider center guard for projected scenery. Do not extend the actor logic
 * beyond the V063 bounds: projection may accept a center off the screen if
 * the sprite itself overlaps the viewport. The old 4:3 limits are untouched. */
static inline unsigned rg_sprite_bound_v065(unsigned site,unsigned old,unsigned enabled,unsigned scenery_margin){
 unsigned base=rg_sprite_bound(site,old,enabled);
 if(!enabled||!scenery_margin)return base;
 switch(site){
 case 0xd61e:case 0xd772:case 0xd906:case 0xda44:return old==0xff41u?0xfec1u:base;
 case 0xd62e:case 0xd782:case 0xd916:case 0xda54:return old==0xbfu?0x13fu:base;
 default:return base;
 }
}
#endif
