#ifndef RG_HD_POLICY_V077_H
#define RG_HD_POLICY_V077_H
/* Keep one logical CPU available for game/audio/OS work; cap the pool for low power devices. */
#define RG_LANES 3u
static inline unsigned rg_hd_lanes(unsigned processors){
 return processors<=2u?1u:processors>=4u?3u:2u;
}
#endif
