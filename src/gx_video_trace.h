/* Recent presented frames and video-device state. Written only on F12. */
#ifndef GX_VIDEO_TRACE_H
#define GX_VIDEO_TRACE_H
#define GX_TRACE_COUNT 96u
typedef struct {
 uint64_t frame;
 uint32_t width, resolution, shader, sprite_dma_copies;
 uint8_t sprites[0x2000], dma_sprites[0x1000];
 uint8_t object_regs[8], object_set[16], mixer[0x100], blender[32];
 uint8_t tile_regs[64], tile_banks[16];
 uint8_t tiles[sizeof(((GXTileMem *)0)->ram)];
 uint32_t pixels[512*224];
} GXVideoTraceFrame;
static GXVideoTraceFrame gx_trace[GX_TRACE_COUNT];
static unsigned gx_trace_next,gx_trace_count;
static void gx_trace_frame(const GXBoard *board,const uint8_t *m){
 GXVideoTraceFrame *f=&gx_trace[gx_trace_next];
 f->frame=board->video.frames;
 f->width=gx_image_width;
 f->resolution=gx_resolution;
 f->shader=menu.crt;
 f->sprite_dma_copies=(uint32_t)board->video.dma_copied;
 memcpy(f->sprites,m+0xd20000,sizeof f->sprites);
 memcpy(f->dma_sprites,board->video.sprite_buffer,sizeof f->dma_sprites);
 memcpy(f->object_regs,m+0xd48000,sizeof f->object_regs);
 memcpy(f->object_set,m+0xd4a010,sizeof f->object_set);
 memcpy(f->mixer,m+0xd50000,sizeof f->mixer);
 memcpy(f->blender,m+0xd80000,sizeof f->blender);
 memcpy(f->tile_regs,board->tiles.regs,sizeof f->tile_regs);
 memcpy(f->tile_banks,m+0xd44000,sizeof f->tile_banks);
 memcpy(f->tiles,board->tiles.ram,sizeof f->tiles);
 memcpy(f->pixels,gx_renderer.image,f->width*224*sizeof(uint32_t));
 gx_trace_next=(gx_trace_next+1)%GX_TRACE_COUNT;
 if(gx_trace_count<GX_TRACE_COUNT)gx_trace_count++;
}
static void gx_trace_save(void){
 if(!gx_trace_count)return;
 _mkdir("diagnostics");
 SYSTEMTIME now;
 GetLocalTime(&now);
 char path[128],temporary[136];
 snprintf(path,sizeof path,"diagnostics/video_%04u%02u%02u_%02u%02u%02u_%03u.gxtrace",
          now.wYear,now.wMonth,now.wDay,now.wHour,now.wMinute,now.wSecond,now.wMilliseconds);
 snprintf(temporary,sizeof temporary,"%s.tmp",path);
 FILE *out=fopen(temporary,"wb");
 int ok=out!=NULL;
 if(out){
  uint32_t header[]={0x52545847u,1,gx_trace_count,sizeof(GXVideoTraceFrame)};
  ok=fwrite(header,sizeof header,1,out)==1;
  for(unsigned i=0;i<gx_trace_count&&ok;i++){
   unsigned index=(gx_trace_next+GX_TRACE_COUNT-gx_trace_count+i)%GX_TRACE_COUNT;
   ok=fwrite(&gx_trace[index],sizeof(GXVideoTraceFrame),1,out)==1;
  }
  if(fclose(out))ok=0;
  if(ok)ok=MoveFileExA(temporary,path,MOVEFILE_WRITE_THROUGH)!=0;
  if(!ok)DeleteFileA(temporary);
 }
 printf("GX_VIDEO_TRACE saved=%d frames=%u path=%s\n",ok,gx_trace_count,path);
 MessageBoxA(gx_window,
  ok?(gx_english?"Recent frames saved. Run DIAGNOSTIC.cmd to collect the report.":"Images recentes enregistrees. Lance DIAGNOSTIC.cmd pour creer le rapport."):
     (gx_english?"Could not save the capture.":"Impossible d'enregistrer la capture."),
  "Run and Gun 2",MB_OK|(ok?MB_ICONINFORMATION:MB_ICONERROR));
}
#endif
