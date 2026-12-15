#ifndef RG_PREVIEW_V089_H
#define RG_PREVIEW_V089_H
#include "wide_policy_v074.h"
#include <string.h>
typedef struct {unsigned wide,scale;} RGPreviewRaster;
typedef struct {unsigned wide,scale,crt,strength,grid,w,h,vsync,mp_cap;} RGPreviewGraphics;
typedef struct {unsigned row,confirm,service,language,volume,custom,mask,aspect,resolution,fullscreen,page,revision;} RGPreviewPanel;
static inline RGPreviewRaster rg_preview_raster(unsigned aspect,unsigned resolution,unsigned mode,unsigned stage,unsigned sub){
 return (RGPreviewRaster){rg_wide_active(aspect,mode,stage,sub),rg_court_scene(mode,stage)?resolution:1};
}
static inline int rg_preview_raster_equal(RGPreviewRaster a,RGPreviewRaster b){return a.wide==b.wide&&a.scale==b.scale;}
static inline int rg_preview_graphics_equal(RGPreviewGraphics a,RGPreviewGraphics b){return a.wide==b.wide&&a.scale==b.scale&&a.crt==b.crt&&a.strength==b.strength&&a.grid==b.grid&&a.w==b.w&&a.h==b.h&&a.vsync==b.vsync&&a.mp_cap==b.mp_cap;}
static inline int rg_preview_panel_equal(RGPreviewPanel a,RGPreviewPanel b){return a.row==b.row&&a.confirm==b.confirm&&a.service==b.service&&a.language==b.language&&a.volume==b.volume&&a.custom==b.custom&&a.mask==b.mask&&a.aspect==b.aspect&&a.resolution==b.resolution&&a.fullscreen==b.fullscreen&&a.page==b.page&&a.revision==b.revision;}
#endif
