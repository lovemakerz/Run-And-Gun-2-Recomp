#ifndef RG_MULTIPASS_V087_H
#define RG_MULTIPASS_V087_H
/* Included by the Vulkan host after declarations of the device and queue.
 * External presets are optional, pinned to the official librashader C ABI 2.
 * Three separate command buffers: upload, real Slang passes, present copy. */
#include <wchar.h>
#define LIBRA_RUNTIME_VULKAN
#include "librashader.h"
#define RG_MP_FIRST 12u
#define RG_MP_LAST 16u
#define RG_MP_MASK 0x1f000u
#define RG_MP_FUNCTIONS(X) X(libra_instance_abi_version) X(libra_instance_api_version) X(libra_preset_create) X(libra_preset_free) X(libra_error_print) X(libra_error_free) X(libra_vk_filter_chain_create) X(libra_vk_filter_chain_frame) X(libra_vk_filter_chain_free)
#define RG_MP_DECLARE(f) static PFN_##f rg_##f;
RG_MP_FUNCTIONS(RG_MP_DECLARE)
#undef RG_MP_DECLARE
static HMODULE rg_mp_dll;
static libra_vk_filter_chain_t rg_mp_chain;
static unsigned rg_mp_mode,rg_mp_failed,rg_mp_active,rg_mp_loader_version;
static size_t rg_mp_frames;
static unsigned rg_mp_can_blit,rg_mp_linear_blit;
static unsigned rg_mp_dynamic,rg_mp_last_iw,rg_mp_last_ih,rg_mp_last_ow,rg_mp_last_oh;
typedef struct {double prepare,acquire,upload,record,library,wait;} RGMPPerf;
static unsigned rg_mp_record_count[17];static RGMPPerf rg_mp_total[17];static double rg_mp_library_ms;
static double rg_mp_clock_ms(void){LARGE_INTEGER t,f;QueryPerformanceCounter(&t);QueryPerformanceFrequency(&f);return 1000.0*(double)t.QuadPart/(double)f.QuadPart;}
static void rg_mp_print_perf(const char *tag,unsigned mode){unsigned n=rg_mp_record_count[mode];if(!n)return;RGMPPerf *p=&rg_mp_total[mode];fprintf(stderr,"LIVE_MULTIPASS_%s mode=%u frames=%u prepare_ms=%.3f acquire_ms=%.3f upload_ms=%.3f record_ms=%.3f library_ms=%.3f submit_present_wait_ms=%.3f\n",tag,mode,n,p->prepare/n,p->acquire/n,p->upload/n,p->record/n,p->library/n,p->wait/n);}
static void rg_mp_perf(unsigned mode,RGMPPerf p){if(mode<12u||mode>16u)return;unsigned n=++rg_mp_record_count[mode];RGMPPerf *a=&rg_mp_total[mode];a->prepare+=p.prepare;a->acquire+=p.acquire;a->upload+=p.upload;a->record+=p.record;a->library+=p.library;a->wait+=p.wait;if(n==1||n%120==0)rg_mp_print_perf("PERF",mode);}
static void rg_mp_report(void){for(unsigned m=12;m<=16;m++)rg_mp_print_perf("RESULT",m);}
static VkFormat rg_mp_swap_format;
static VkCommandBuffer rg_mp_filter_cmd,rg_mp_copy_cmd;
typedef struct {VkImage input,output;VkDeviceMemory input_mem,output_mem;unsigned iw,ih,ow,oh;} RGMPImages;
/* Keep old image handles alive until the chain is released; framebuffers and
 * history may reference them. At most six resolution/aspect combinations. */
static RGMPImages rg_mp_images[6];
static const char *rg_mp_name(unsigned mode){static const char *const names[]={"CRT Geom Deluxe","CRT Guest Advanced","CRT Guest Advanced HD","CRT Guest Advanced NTSC","CRT Royale"};return mode>=RG_MP_FIRST&&mode<=RG_MP_LAST?names[mode-RG_MP_FIRST]:"Slang";}
static int rg_mp_error(libra_error_t error,const char *op){if(!error)return 0;fprintf(stderr,"LIVE_MULTIPASS_ERROR %s\n",op);if(rg_libra_error_print)rg_libra_error_print(error);if(rg_libra_error_free)rg_libra_error_free(&error);return 1;}
static void rg_mp_free_images(RGMPImages *im){if(im->input)vkDestroyImage(vd,im->input,NULL);if(im->output)vkDestroyImage(vd,im->output,NULL);if(im->input_mem)vkFreeMemory(vd,im->input_mem,NULL);if(im->output_mem)vkFreeMemory(vd,im->output_mem,NULL);memset(im,0,sizeof *im);}
static void rg_mp_reset_commands(void){if(vcmd)vkResetCommandBuffer(vcmd,0);if(rg_mp_filter_cmd)vkResetCommandBuffer(rg_mp_filter_cmd,0);if(rg_mp_copy_cmd)vkResetCommandBuffer(rg_mp_copy_cmd,0);}
static void rg_mp_release(void){
 if(!vd)return;
 if(rg_mp_chain||rg_mp_mode){vkDeviceWaitIdle(vd);rg_mp_reset_commands();if(rg_mp_chain)rg_mp_error(rg_libra_vk_filter_chain_free(&rg_mp_chain),"free");rg_mp_chain=NULL;}
 for(unsigned i=0;i<6;i++)rg_mp_free_images(&rg_mp_images[i]);
 rg_mp_mode=rg_mp_active=0;rg_mp_frames=0;rg_mp_last_iw=rg_mp_last_ih=rg_mp_last_ow=rg_mp_last_oh=0;
}
static void rg_mp_unload(void){if(rg_mp_dll)FreeLibrary(rg_mp_dll);rg_mp_dll=NULL;}
static int rg_mp_load(void){
 if(rg_mp_dll)return 1;
 wchar_t path[32768];DWORD n=GetEnvironmentVariableW(L"RUNGUN_MP_DLL",path,32768);if(!n||n>=32768)return 0;
 rg_mp_dll=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);if(!rg_mp_dll){fprintf(stderr,"LIVE_MULTIPASS_DLL_ERROR %lu\n",(unsigned long)GetLastError());return 0;}
 #define RG_MP_LOAD(f) do{FARPROC p=GetProcAddress(rg_mp_dll,#f);if(!p)goto failed;memcpy(&rg_##f,&p,sizeof rg_##f);}while(0);
 RG_MP_FUNCTIONS(RG_MP_LOAD)
 #undef RG_MP_LOAD
 if(rg_libra_instance_abi_version()!=2||rg_libra_instance_api_version()<5)goto failed;
 fprintf(stderr,"LIVE_MULTIPASS_LIBRARY ABI=2 API=%zu\n",(size_t)rg_libra_instance_api_version());return 1;
failed:rg_mp_unload();fputs("LIVE_MULTIPASS incompatible library\n",stderr);return 0;
}
static int rg_mp_create_image(unsigned w,unsigned h,VkFormat format,VkImageUsageFlags usage,VkImage *image,VkDeviceMemory *memory){
 VkImageCreateInfo ci={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.imageType=VK_IMAGE_TYPE_2D,.format=format,.extent={w,h,1},.mipLevels=1,.arrayLayers=1,.samples=VK_SAMPLE_COUNT_1_BIT,.tiling=VK_IMAGE_TILING_OPTIMAL,.usage=usage,.sharingMode=VK_SHARING_MODE_EXCLUSIVE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED};
 if(vkCreateImage(vd,&ci,NULL,image)!=VK_SUCCESS)return 0;
 VkMemoryRequirements req;vkGetImageMemoryRequirements(vd,*image,&req);VkPhysicalDeviceMemoryProperties props;vkGetPhysicalDeviceMemoryProperties(vp,&props);uint32_t t=0;for(;t<props.memoryTypeCount;t++)if((req.memoryTypeBits&(1u<<t))&&(props.memoryTypes[t].propertyFlags&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))break;if(t==props.memoryTypeCount)return 0;
 VkMemoryAllocateInfo a={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=t};if(vkAllocateMemory(vd,&a,NULL,memory)!=VK_SUCCESS)return 0;return vkBindImageMemory(vd,*image,*memory,0)==VK_SUCCESS;
}
static int rg_mp_open_chain(unsigned mode){
 if(rg_mp_mode==mode&&rg_mp_chain)return 1;
 rg_mp_release();
 if(!rg_mp_load())return 0;
 wchar_t var[32],path[32768];swprintf(var,32,L"RUNGUN_MP_%u",mode);DWORD n=GetEnvironmentVariableW(var,path,32768);if(!n||n>=32768)return 0;
 int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,path,-1,NULL,0,NULL,NULL);if(size<=0)return 0;char *utf8=malloc((size_t)size);if(!utf8)return 0;if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,path,-1,utf8,size,NULL,NULL)){free(utf8);return 0;}
 libra_shader_preset_t preset=NULL;int failed=rg_mp_error(rg_libra_preset_create(utf8,&preset),"preset create");free(utf8);if(failed){if(preset)rg_mp_error(rg_libra_preset_free(&preset),"preset free");return 0;}
 struct libra_device_vk_t dev={.physical_device=vp,.instance=vi,.device=vd,.queue=vq,.entry=vkGetInstanceProcAddr};
 struct filter_chain_vk_opt_t opt={.version=5,.frames_in_flight=1,.force_no_mipmaps=false,.use_dynamic_rendering=rg_mp_dynamic!=0,.disable_cache=true};
 double compile_start=rg_mp_clock_ms();fprintf(stderr,"LIVE_MULTIPASS_COMPILING %s\n",rg_mp_name(mode));fflush(stderr);
 /* The create API consumes the preset on success or error. */
 if(rg_mp_error(rg_libra_vk_filter_chain_create(&preset,dev,&opt,&rg_mp_chain),"chain create")){rg_mp_chain=NULL;return 0;}
 if(!rg_mp_chain)return 0;rg_mp_mode=mode;rg_mp_frames=0;fprintf(stderr,"LIVE_MULTIPASS_READY %s compile_ms=%.2f dynamic=%u\n",rg_mp_name(mode),rg_mp_clock_ms()-compile_start,rg_mp_dynamic);return 1;
}
static RGMPImages *rg_mp_prepare(unsigned mode,unsigned iw,unsigned ih,unsigned ow,unsigned oh){
 if(mode<RG_MP_FIRST||mode>RG_MP_LAST||(rg_mp_failed&(1u<<mode))||!iw||!ih||!ow||!oh)return NULL;
 VkPhysicalDeviceProperties props;vkGetPhysicalDeviceProperties(vp,&props);
 if(rg_mp_loader_version<VK_API_VERSION_1_1||props.apiVersion<VK_API_VERSION_1_1||ow>props.limits.maxImageDimension2D||oh>props.limits.maxImageDimension2D||iw>props.limits.maxImageDimension2D||ih>props.limits.maxImageDimension2D)goto failed;
 if(!rg_mp_filter_cmd){VkCommandBuffer cmds[2];VkCommandBufferAllocateInfo ci={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=vcp,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=2};if(vkAllocateCommandBuffers(vd,&ci,cmds)!=VK_SUCCESS)goto failed;rg_mp_filter_cmd=cmds[0];rg_mp_copy_cmd=cmds[1];}
 if(!rg_mp_open_chain(mode))goto failed;
 RGMPImages *im=NULL;for(unsigned i=0;i<6;i++){RGMPImages *x=&rg_mp_images[i];if(x->input&&x->output&&x->iw==iw&&x->ih==ih&&x->ow==ow&&x->oh==oh)return x;if(!x->input&&!im)im=x;}
 if(!im){rg_mp_release();if(!rg_mp_open_chain(mode))goto failed;im=&rg_mp_images[0];}
 if(!rg_mp_create_image(iw,ih,VK_FORMAT_B8G8R8A8_UNORM,VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,&im->input,&im->input_mem)||!rg_mp_create_image(ow,oh,rg_mp_swap_format,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,&im->output,&im->output_mem))goto failed;
 im->iw=iw;im->ih=ih;im->ow=ow;im->oh=oh;return im;
failed:rg_mp_release();rg_mp_failed|=1u<<mode;fprintf(stderr,"LIVE_MULTIPASS_FALLBACK mode=%u preparation\n",mode);return NULL;
}
static void rg_mp_barrier(VkCommandBuffer cmd,VkImage image,VkImageLayout old_layout,VkImageLayout new_layout,VkAccessFlags from,VkAccessFlags to,VkPipelineStageFlags src_stage,VkPipelineStageFlags dst_stage){VkImageMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=from,.dstAccessMask=to,.oldLayout=old_layout,.newLayout=new_layout,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=image,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};vkCmdPipelineBarrier(cmd,src_stage,dst_stage,0,0,NULL,0,NULL,1,&b);}
static int rg_mp_begin(VkCommandBuffer cmd){VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};return vkResetCommandBuffer(cmd,0)==VK_SUCCESS&&vkBeginCommandBuffer(cmd,&begin)==VK_SUCCESS;}
static int rg_mp_record(RGMPImages *im,unsigned mode,unsigned stride,uint32_t index,RGDisplayRect rect,VkCommandBuffer *cmds){
 if(!rg_mp_begin(vcmd))goto failed;
 rg_mp_barrier(vcmd,im->input,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
 VkBufferImageCopy upload={.bufferRowLength=stride,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={im->iw,im->ih,1}};vkCmdCopyBufferToImage(vcmd,vin,im->input,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&upload);
 rg_mp_barrier(vcmd,im->input,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT|VK_PIPELINE_STAGE_VERTEX_SHADER_BIT);
 rg_mp_barrier(vcmd,im->output,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,0,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
 if(vkEndCommandBuffer(vcmd)!=VK_SUCCESS||!rg_mp_begin(rg_mp_filter_cmd))goto failed;
 struct libra_image_vk_t input={.handle=im->input,.format=VK_FORMAT_B8G8R8A8_UNORM,.width=im->iw,.height=im->ih},output={.handle=im->output,.format=rg_mp_swap_format,.width=im->ow,.height=im->oh};
 struct libra_viewport_t viewport={.x=0,.y=0,.width=im->ow,.height=im->oh};
 struct frame_vk_opt_t options={.version=5,.clear_history=rg_mp_last_iw!=im->iw||rg_mp_last_ih!=im->ih||rg_mp_last_ow!=im->ow||rg_mp_last_oh!=im->oh,.frame_direction=1,.rotation=0,.total_subframes=1,.current_subframe=1,.aspect_ratio=(float)im->ow/(float)im->oh,.frames_per_second=59.18f,.frametime_delta=17};
 if(options.clear_history)fprintf(stderr,"LIVE_MULTIPASS_SIZE mode=%u source=%ux%u output=%ux%u viewport=%dx%d cap=%u\n",mode,im->iw,im->ih,im->ow,im->oh,rect.w,rect.h,menu.mp_cap);
 double lib_start=rg_mp_clock_ms();
 if(rg_mp_error(rg_libra_vk_filter_chain_frame(&rg_mp_chain,rg_mp_filter_cmd,rg_mp_frames,input,output,&viewport,NULL,&options),"frame"))goto failed;
 rg_mp_library_ms=rg_mp_clock_ms()-lib_start;
 rg_mp_last_iw=im->iw;rg_mp_last_ih=im->ih;rg_mp_last_ow=im->ow;rg_mp_last_oh=im->oh;
 if(vkEndCommandBuffer(rg_mp_filter_cmd)!=VK_SUCCESS||!rg_mp_begin(rg_mp_copy_cmd))goto failed;
 rg_mp_barrier(rg_mp_copy_cmd,im->output,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
 VkImage swap=vimages[index];rg_mp_barrier(rg_mp_copy_cmd,swap,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
 if(rect.x||rect.y||(unsigned)rect.w!=vextent.width||(unsigned)rect.h!=vextent.height){VkClearColorValue black={{0.0f,0.0f,0.0f,1.0f}};VkImageSubresourceRange range={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};vkCmdClearColorImage(rg_mp_copy_cmd,swap,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&black,1,&range);rg_mp_barrier(rg_mp_copy_cmd,swap,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);}
 if(im->ow==(unsigned)rect.w&&im->oh==(unsigned)rect.h){VkImageCopy copy={.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.dstOffset={rect.x,rect.y,0},.extent={im->ow,im->oh,1}};vkCmdCopyImage(rg_mp_copy_cmd,im->output,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,swap,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);}
 else {VkImageBlit blit={.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.srcOffsets={{0,0,0},{(int32_t)im->ow,(int32_t)im->oh,1}},.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.dstOffsets={{rect.x,rect.y,0},{rect.x+rect.w,rect.y+rect.h,1}}};vkCmdBlitImage(rg_mp_copy_cmd,im->output,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,swap,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&blit,rg_mp_linear_blit?VK_FILTER_LINEAR:VK_FILTER_NEAREST);}
 rg_mp_barrier(rg_mp_copy_cmd,swap,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,VK_ACCESS_TRANSFER_WRITE_BIT,0,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
 if(vkEndCommandBuffer(rg_mp_copy_cmd)!=VK_SUCCESS)goto failed;
 cmds[0]=vcmd;cmds[1]=rg_mp_filter_cmd;cmds[2]=rg_mp_copy_cmd;rg_mp_frames++;rg_mp_active=mode;return 1;
failed:rg_mp_reset_commands();rg_mp_release();rg_mp_failed|=1u<<mode;fprintf(stderr,"LIVE_MULTIPASS_FALLBACK mode=%u recording\n",mode);return 0;
}
#undef RG_MP_FUNCTIONS
#endif
