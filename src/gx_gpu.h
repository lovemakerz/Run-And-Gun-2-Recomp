/* Narrow host adapter around the unchanged V104 Vulkan/Slang backend. */
#ifndef GX_GPU_H
#define GX_GPU_H
#include "gx_shader_catalog.h"
#include "gx_presentation.h"
#include "gx_hd.h"
#define RG_VULKAN 1
#define RG_MULTIPASS 1
#define RG_HD_MAX_SCALE 3u
#define RG_HD_MAX_PIXELS GX_HD_MAX_PIXELS
typedef GXViewport RGDisplayRect;
static struct {unsigned crt,shader_mask,vsync,mp_cap,open;} menu;
static unsigned envnum(const char *n,unsigned fallback){const char *v=getenv(n);return v?(unsigned)strtoul(v,NULL,0):fallback;}
static const char *rg_crt_name(unsigned mode){return gx_shader_name(mode);}
#include "../gpu_v104/pixel_pack_v098.h"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#pragma GCC diagnostic ignored "-Wcast-function-type"
#include "../gpu_v104/crt_vulkan_v087.h"
#pragma GCC diagnostic pop
static void gx_gpu_environment(void){
 char cwd[4096];wchar_t root[4096],path[8192],key[32];if(!_getcwd(cwd,sizeof cwd))return;
 if(!MultiByteToWideChar(CP_ACP,0,cwd,-1,root,4096))return;
 swprintf(path,8192,L"%ls/shaders_v104/runtime/librashader.dll",root);SetEnvironmentVariableW(L"RUNGUN_MP_DLL",path);
 static const wchar_t *names[]={L"crt-geom-deluxe",L"crt-guest-advanced",L"crt-guest-advanced-hd",L"crt-guest-advanced-ntsc",L"crt-royale"};
 for(unsigned i=0;i<5;i++){swprintf(path,8192,L"%ls/shaders_v104/presets/crt/%ls.slangp",root,names[i]);swprintf(key,32,L"RUNGUN_MP_%u",12+i);SetEnvironmentVariableW(key,path);if(GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES)menu.shader_mask|=1u<<(12+i);}
 printf("GX_SHADER_CATALOG profiles=%u excluded=CRT_NES_Mini single_pass_mask=%u multipass_mask=%u\n",(unsigned)GX_SHADER_COUNT,RG_SLANG_MASK,menu.shader_mask);
}
#endif
