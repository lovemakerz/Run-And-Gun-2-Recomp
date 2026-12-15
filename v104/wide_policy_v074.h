#ifndef RG_WIDE_POLICY_V074_H
#define RG_WIDE_POLICY_V074_H
enum { RG_WIDE_OFF=0, RG_WIDE_AUTO=1, RG_WIDE_FORCE=2 };
static inline unsigned rg_wide_valid_mode(unsigned m){return m<=RG_WIDE_FORCE?m:RG_WIDE_OFF;}
static inline const char *rg_wide_mode_name(unsigned m){return m==RG_WIDE_AUTO?"auto":m==RG_WIDE_FORCE?"forced":"4:3";}
static inline unsigned rg_court_scene(unsigned mode,unsigned stage){return mode==2&&(stage==4||stage==5||stage==0x0b);}
static inline unsigned rg_relocate_hud(unsigned mode,unsigned stage){return mode==2&&stage==5;}
static inline unsigned rg_wide_active(unsigned policy,unsigned mode,unsigned stage,unsigned sub){
 (void)sub;
 return policy==RG_WIDE_FORCE||(policy==RG_WIDE_AUTO&&mode==2&&(stage==4||stage==5||stage==0x0b));
}
static inline unsigned rg_wide_manual(unsigned active){return active?RG_WIDE_OFF:RG_WIDE_FORCE;}
#endif
