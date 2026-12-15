#ifndef RG_MULTIPASS_POLICY_V087_H
#define RG_MULTIPASS_POLICY_V087_H
static inline unsigned rg_mp_source_scale(unsigned mode,unsigned requested){return mode>=12u&&mode<=16u&&mode!=14u?1u:requested;}
/* 0 Auto (legacy mailbox preference), 1 FIFO, 2 Immediate if available. */
static inline unsigned rg_present_choice(unsigned pref,int immediate,int mailbox){
 if(pref==1)return 2;
 if(pref==2)return immediate?0u:mailbox?1u:2u;
 return mailbox?1u:immediate?0u:2u;
}
/* Cap the shader viewport, not the emulated raster or the window. Never upscale here. */
static inline void rg_mp_output_size(unsigned cap,unsigned *w,unsigned *h){
 unsigned maxh=cap==1?1080u:cap==2?720u:0u;
 if(maxh&&*h>maxh&&*w){unsigned x=(unsigned)(((unsigned long long)*w*maxh+*h/2)/ *h);*w=x?x:1;*h=maxh;}
}
#endif
