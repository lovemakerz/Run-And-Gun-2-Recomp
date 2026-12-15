#ifndef RG_SPRITE_VISIBILITY_V063_H
#define RG_SPRITE_VISIBILITY_V063_H
/* Preserve the original CMP.W flags and only alter the bound in wide play. */
static inline unsigned rg_sprite_negative(unsigned site){return site==0xd61e||site==0xd772||site==0xd906||site==0xda44||site==0x2b074;}
static inline unsigned rg_sprite_bound(unsigned site,unsigned old,unsigned enabled){
 if(!enabled)return old;
 switch(site){
 case 0xd61e:case 0xd772:case 0xd906:case 0xda44:return old==0xff41u?0xff01u:old;
 case 0xd62e:case 0xd782:case 0xd916:case 0xda54:return old==0xbfu?0xffu:old;
 case 0x2b074:return old==0xff01u?0xfec1u:old;
 case 0x2b09a:return old==0x100u?0x140u:old;
 default:return old;
 }
}
static inline unsigned rg_sprite_recovered(unsigned site,unsigned old,unsigned bound,unsigned value){value&=65535u;return rg_sprite_negative(site)?(value<=old&&value>bound):(value>old&&value<=bound);}
#ifdef RG_LIVE
unsigned rg_live_sprite_limit(unsigned site,unsigned old,unsigned value);
#else
static inline unsigned rg_live_sprite_limit(unsigned site,unsigned old,unsigned value){(void)site;(void)value;return old;}
#endif
#endif
