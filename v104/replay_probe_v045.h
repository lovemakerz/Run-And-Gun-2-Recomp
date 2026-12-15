/* Optional observation only. No emulated bus transactions are introduced. */
#ifndef RG_REPLAY_PROBE_V045_H
#define RG_REPLAY_PROBE_V045_H
static unsigned probe_enabled, probe_frame=UINT32_MAX, probe_seen[9], probe_omitted;
static void probe_init(void){probe_enabled=getenv("RUNGUN_REPLAY_PROBE")!=NULL;}
static int probe_active(void){return probe_enabled&&vblank_count>=watch_begin&&vblank_count<=watch_end;}
static uint32_t probe_ptr(void){return watch_be32(sprite[bank]+0x16b0);}
static int probe_allow(unsigned kind){
 if(!probe_active())return 0;
 if(probe_frame!=vblank_count){
  if(probe_omitted)printf("REPLAY_PROBE_DROP frame=%u count=%u\n",probe_frame,probe_omitted);
  probe_frame=vblank_count;memset(probe_seen,0,sizeof probe_seen);probe_omitted=0;
 }
 if(probe_seen[kind]++>=4){probe_omitted++;return 0;}
 return 1;
}
static void probe_event(const char *event,uint32_t addr,unsigned width,uint32_t value){
 const unsigned char *s=sprite[bank]+0x1100;
 printf("REPLAY_PROBE event=%s frame=%u step=%llu pc=%06x bank=%u mode=%02x/%02x/%02x sr=%04x d0=%08x a0=%08x a1=%08x r0627=%02x r0602=%02x p1118=%08x ptr=%08x addr=%06x width=%u value=%08x command0=%02x command1=%02x response=%02x requests=%u replies=%u zpc=%04x pending=%u zirq=%u znmi=%u\n",event,vblank_count,steps,pc,bank,s[0],s[1],s[2],sr,d[0],a[0],a[1],ram[0x627],ram[0x602],watch_be32(sprite[bank]+0x1118),probe_ptr(),addr,width,value,link.command[0],link.command[1],link.response,link.requests,link.replies,zpc,link.irq_pending,zirq_count,znmi_count);
}
static void probe_tick(uint32_t p){
 unsigned kind;
 switch(p){case 0x1269c:kind=0;break;case 0x126b8:kind=1;break;case 0x1284c:kind=2;break;case 0x126c0:kind=3;break;case 0x12a44:kind=4;break;default:return;}
 if(probe_allow(kind))probe_event("pc",0,0,0);
}
static int probe_overlap(uint32_t x,unsigned n,uint32_t y,unsigned m){return x<y+m&&y<x+n;}
static void probe_read(uint32_t x,unsigned n,uint32_t v){
 if(!probe_active())return;
 /* Record actual returned data, including the CMP operand, not another bus read. */
 if(pc==0x126b8||((pc>=0x1269c&&pc<=0x126c0)&&
  (probe_overlap(x,n,0x380627,1)||probe_overlap(x,n,0x380602,1)||probe_overlap(x,n,0x6016b0,4)))){
  if(probe_allow(pc==0x126b8?5:6))probe_event("read",x,n,v);
 }
}
static void probe_write(uint32_t x,unsigned n,uint32_t v){
 if(!probe_active())return;
 uint32_t ptr=probe_ptr()&0xffffffu;
 if(probe_overlap(x,n,0x6016b0,4)||probe_overlap(x,n,0x601118,4)||probe_overlap(x,n,0x380627,1)||probe_overlap(x,n,0x380602,1)){
  if(probe_allow(7))probe_event("control_write",x,n,v);
 }else if(ptr&&probe_overlap(x,n,ptr,4)){
  if(probe_allow(8))probe_event("target_write",x,n,v);
 }
}
#endif
