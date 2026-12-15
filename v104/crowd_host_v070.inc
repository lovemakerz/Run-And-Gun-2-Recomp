#include "crowd_projection_v070.h"
/* Supplementary display-only sprites. Original DMA is never modified. */
typedef struct {unsigned frame,original,other;} RGCrowdEntry;
static RGCrowdEntry crowd_entries[2][256];
static uint8_t crowd_extra[4096];
static unsigned crowd_enabled=1,crowd_count;
static unsigned long long crowd_writes,crowd_frames,crowd_total;
void rg_crowd_write(unsigned frame,unsigned bank,unsigned slot,unsigned original,unsigned other){
 if(bank<2&&slot<256)crowd_entries[bank][slot]=(RGCrowdEntry){frame,original,other};
 crowd_writes++;
}
static void crowd_build(const uint8_t *state,unsigned frame,unsigned bank){
 memset(crowd_extra,0,sizeof crowd_extra);crowd_count=0;
 if(!crowd_enabled||bank>1)return;
 const uint8_t *dma=state+RG_PREFIX-0x1000;
 for(unsigned i=0;i<256;i++){
  const uint8_t *src=dma+i*16;RGCrowdEntry *c=&crowd_entries[bank][i];
  if(!(src[0]&128)||c->frame!=frame||rg_crowd_be16(src+6)!=c->original||!rg_crowd_is_asset(rg_crowd_be16(src+2),rg_crowd_be16(src+12)))continue;
  uint8_t *dst=crowd_extra+i*16;memcpy(dst,src,16);dst[0]^=0x10;dst[6]=(uint8_t)(c->other>>8);dst[7]=(uint8_t)c->other;crowd_count++;
 }
 if(crowd_count){crowd_frames++;crowd_total+=crowd_count;}
}
static void crowd_export(unsigned frame){
 if(!crowd_count)return;
 char path[4096];int n=snprintf(path,sizeof path,"%s_%06u.rgc",mark_prefix,frame);if(n<0||(size_t)n>=sizeof path)return;
 FILE *f=fopen(path,"wb");if(!f){fputs("LIVE_CROWD capture open failed\n",stderr);return;}size_t written=fwrite(crowd_extra,1,sizeof crowd_extra,f);int rc=fclose(f);if(written!=sizeof crowd_extra||rc){remove(path);fputs("LIVE_CROWD capture failed\n",stderr);}
}
