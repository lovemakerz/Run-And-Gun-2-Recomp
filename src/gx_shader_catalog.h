#ifndef GX_SHADER_CATALOG_H
#define GX_SHADER_CATALOG_H
static const unsigned gx_shader_ids[]={0,1,2,3,4,5,6,7,9,10,11,12,13,14,15,16};
#define GX_SHADER_COUNT (sizeof gx_shader_ids/sizeof gx_shader_ids[0])
static inline unsigned gx_shader_valid(unsigned id){for(unsigned i=0;i<GX_SHADER_COUNT;i++)if(id==gx_shader_ids[i])return id;return 0;}
static inline unsigned gx_shader_next(unsigned id){for(unsigned i=0;i<GX_SHADER_COUNT;i++)if(id==gx_shader_ids[i])return gx_shader_ids[(i+1)%GX_SHADER_COUNT];return 0;}
static inline const char *gx_shader_name(unsigned id){switch(id){case 1:return "EasyMode doux";case 2:return "Lottes RGB";case 3:return "EasyMode";case 4:return "Lottes Shadow Mask";case 5:return "Lottes Courbe";case 6:return "CRT Aperture";case 7:return "CRT Pi";case 9:return "Composite analogique";case 10:return "S-Video analogique";case 11:return "Scanlines pures";case 12:return "CRT Geom Deluxe";case 13:return "CRT Guest Advanced";case 14:return "CRT Guest Advanced HD";case 15:return "CRT Guest Advanced NTSC";case 16:return "CRT Royale";default:return "Desactive / Off";}}
#endif
