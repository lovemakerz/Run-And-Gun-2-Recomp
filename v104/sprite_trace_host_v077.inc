#include "sprite_trace_v068.h"
#define RG_TRACE_MAX 2048u
typedef struct {unsigned site,old,bound,value,a0,a1,a5;} Projection;
typedef struct {unsigned frame,pc,a0,a5;} Writer;
static Projection proj[RG_TRACE_MAX];static unsigned proj_frame,proj_n,proj_lost,trace_bank,trace_dma_frame,trace_on;
static Writer writers[2][256][3]; /* flags, code, x */
void rg_trace_projection(unsigned frame,unsigned site,unsigned old,unsigned bound,unsigned value,unsigned a0,unsigned a1,unsigned a5){
 if(!trace_on)return;
 if(frame!=proj_frame){proj_frame=frame;proj_n=proj_lost=0;}
 if(proj_n==RG_TRACE_MAX){proj_lost++;return;}proj[proj_n++]=(Projection){site,old,bound,value,a0,a1,a5};
}
void rg_trace_write(unsigned frame,unsigned bank,unsigned address,unsigned size,unsigned pc,unsigned a0,unsigned a5){
 if(!trace_on||bank>1||address<0x600000u||address>=0x601000u||size>4)return;
 for(unsigned j=0;j<size&&address+j<0x601000u;j++){unsigned off=address+j-0x600000u,field=off%16,slot=off/16;
  if(field<4||field==6||field==7)writers[bank][slot][field<2?0:field<4?1:2]=(Writer){frame,pc,a0,a5};}
}
void rg_trace_dma(unsigned frame,unsigned bank){trace_dma_frame=frame;trace_bank=bank;}
static unsigned scheduled[4],scheduled_n;
static void trace_schedule(const char *p){if(!p)return;while(*p&&scheduled_n<4){char *end;unsigned long v=strtoul(p,&end,10);if(end==p||v==0||v>1000000||(*end&&*end!=',')){scheduled_n=0;return;}scheduled[scheduled_n++]=(unsigned)v;if(!*end)return;p=end+1;}if(*p)scheduled_n=0;}
static void trace_mark_frame(unsigned frame){for(unsigned i=0;i<scheduled_n;i++)if(scheduled[i]==frame)mark_requested=1;}
static void trace_export(const uint8_t *state,size_t size,unsigned frame){
 char path[4096];int n=snprintf(path,sizeof path,"%s_%06u_trace.csv",mark_prefix,frame);if(n<0||(size_t)n>=sizeof path)return;
 FILE *f=fopen(path,"wb");if(!f){fputs("LIVE_TRACE open failed\n",stderr);return;}
 fprintf(f,"frame,%u,dma_frame,%u,bank,%u,projection_frame,%u,projection_count,%u,overflow,%u,wide,%u\n",frame,trace_dma_frame,trace_bank,proj_frame,proj_frame==frame?proj_n:0,proj_frame==frame?proj_lost:0,wide_active);
 fputs("projection,site,original_bound,effective_bound,value,a0,a1,a5\n",f);
 if(proj_frame==frame)for(unsigned i=0;i<proj_n;i++){Projection *p=&proj[i];fprintf(f,"P,%06x,%04x,%04x,%04x,%08x,%08x,%08x\n",p->site,p->old&65535,p->bound&65535,p->value&65535,p->a0,p->a1,p->a5);}
 if(wide_active&&trace_bank<2&&trace_dma_frame==frame){
  RGSpriteTrace t[256];uint8_t *check=malloc(sizeof wide_rgb);
  if(check&&rg_render_wide_trace_v077(state,size,terrain,sprites,text,check,edge_enabled&&scene_mode==2&&(scene_stage==4||scene_stage==5),NULL,projected&&scenery_margin&&multipart&&scene_mode==2&&(scene_stage==5||scene_stage==0x0b),t,crowd_count?crowd_extra:NULL,rg_relocate_hud(scene_mode,scene_stage))&&!memcmp(check,wide_rgb,sizeof wide_rgb)){
   fputs("sprite,slot,flags,code,attr,raw_x,raw_y,x,y,w,h,plotted,visible,status,flags_frame,flags_pc,flags_a0,flags_a5,code_frame,code_pc,code_a0,code_a5,x_frame,x_pc,x_a0,x_a5\n",f);
   for(unsigned i=0;i<256;i++)if(t[i].active){RGSpriteTrace *a=&t[i];fprintf(f,"S,%u,%04x,%04x,%04x,%04x,%04x,%d,%d,%d,%d,%u,%u,%u",i,a->flags,a->code,a->attr,a->raw_x,a->raw_y,a->x,a->y,a->w,a->h,a->plotted,a->visible,a->status);for(unsigned j=0;j<3;j++){Writer *w=&writers[trace_bank][i][j];fprintf(f,",%u,%06x,%08x,%08x",w->frame,w->pc,w->a0,w->a5);}fputc('\n',f);}
  }else fputs("error,trace render mismatch or allocation failure\n",f);
  free(check);
 }
 if(fclose(f)!=0)fputs("LIVE_TRACE close failed\n",stderr);
}
