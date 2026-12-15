#ifndef RG_PAD_RECOVERY_V065_H
#define RG_PAD_RECOVERY_V065_H
#include <stdint.h>
/* Poll selected pad first; on loss rescan all four slots, with a throttle only
 * when none exists. The callback must clear its sample on failure. */
#define RG_PAD_NONE 4u
#define RG_PAD_RETRY_NS 250000000ull
typedef struct {unsigned slot;uint64_t retry_at;} RGPad;
typedef int (*RGPadProbe)(void*,unsigned);
static inline unsigned rg_pad_poll(RGPad *p,uint64_t now,RGPadProbe probe,void *context){
 unsigned prev=p->slot;
 if(prev<RG_PAD_NONE){if(probe(context,prev))return prev;p->slot=RG_PAD_NONE;p->retry_at=0;}
 if(now<p->retry_at)return RG_PAD_NONE;
 for(unsigned i=0;i<RG_PAD_NONE;i++)if(i!=prev&&probe(context,i)){p->slot=i;p->retry_at=0;return i;}
 p->retry_at=now+RG_PAD_RETRY_NS;return RG_PAD_NONE;
}
static inline int rg_pad_allowed(int focused,int visible,int minimized,int fullscreen,int allow_fullscreen_unfocused){
 return visible&&!minimized&&(focused||(fullscreen&&allow_fullscreen_unfocused));
}
#endif
