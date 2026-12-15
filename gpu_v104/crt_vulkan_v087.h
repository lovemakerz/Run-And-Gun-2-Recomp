#ifndef RG_CRT_VULKAN_V087_H
#define RG_CRT_VULKAN_V087_H
/* Vulkan compute postprocessing, direct transfer into a Win32 swapchain.
 * No OpenGL, no readback. The original host remains the safe fallback. */
#ifdef RG_VULKAN
#define VK_USE_PLATFORM_WIN32_KHR
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include "crt_spirv_v075.h"
#include "multipass_policy_v087.h"
#define RG_VKI(X) X(vkDestroyInstance) X(vkCreateWin32SurfaceKHR) X(vkDestroySurfaceKHR) X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceQueueFamilyProperties) X(vkGetPhysicalDeviceSurfaceSupportKHR) X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) X(vkGetPhysicalDeviceSurfaceFormatsKHR) X(vkGetPhysicalDeviceSurfacePresentModesKHR) X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceFormatProperties) X(vkCreateDevice) X(vkGetDeviceProcAddr)
#define RG_VKD(X) X(vkDestroyDevice) X(vkGetDeviceQueue) X(vkDeviceWaitIdle) X(vkQueueWaitIdle) X(vkCreateSwapchainKHR) X(vkDestroySwapchainKHR) X(vkGetSwapchainImagesKHR) X(vkAcquireNextImageKHR) X(vkQueuePresentKHR) X(vkCreateBuffer) X(vkDestroyBuffer) X(vkGetBufferMemoryRequirements) X(vkAllocateMemory) X(vkFreeMemory) X(vkBindBufferMemory) X(vkMapMemory) X(vkUnmapMemory) X(vkCreateDescriptorSetLayout) X(vkDestroyDescriptorSetLayout) X(vkCreatePipelineLayout) X(vkDestroyPipelineLayout) X(vkCreateShaderModule) X(vkDestroyShaderModule) X(vkCreateComputePipelines) X(vkDestroyPipeline) X(vkCreateDescriptorPool) X(vkDestroyDescriptorPool) X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) X(vkCreateCommandPool) X(vkDestroyCommandPool) X(vkAllocateCommandBuffers) X(vkResetCommandBuffer) X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkCmdBindPipeline) X(vkCmdBindDescriptorSets) X(vkCmdPushConstants) X(vkCmdDispatch) X(vkCmdPipelineBarrier) X(vkCmdCopyBufferToImage) X(vkCreateSemaphore) X(vkDestroySemaphore) X(vkQueueSubmit) X(vkCmdCopyBuffer) X(vkCreateFence) X(vkDestroyFence) X(vkResetFences) X(vkWaitForFences)
#define RG_DECL(fn) static PFN_##fn fn;
RG_DECL(vkGetInstanceProcAddr) RG_DECL(vkCreateInstance) RG_VKI(RG_DECL) RG_VKD(RG_DECL)
#undef RG_DECL
#define RG_VK_MAX_IMAGES 32u
static HMODULE vk_lib;static HWND crt_hwnd;static VkInstance vi;static VkSurfaceKHR vs;static VkPhysicalDevice vp;static VkDevice vd;static VkQueue vq;static uint32_t vfamily;
static VkSwapchainKHR vsc;static VkImage vimages[RG_VK_MAX_IMAGES];static VkSemaphore vdone[RG_VK_MAX_IMAGES],vready;static uint32_t vcount;static VkExtent2D vextent;static uint32_t vrgba;
static VkBuffer vin,vout,vgpu;static VkDeviceMemory vmin,vmout,vmgpu;static VkFence rg_frame_fence;static void *vmap;static VkDescriptorSetLayout vlayout;static VkPipelineLayout vpl;static VkPipeline vpipe,rg_mode_pipelines[12];static unsigned rg_mode_failed;static VkDescriptorPool vpool;static VkDescriptorSet vset;static VkCommandPool vcp;static VkCommandBuffer vcmd;static int crt_attempted,crt_ok,rg_vk_last_frame;static unsigned rg_vk_acquire_timeouts,rg_vk_swap_pref;static VkPresentModeKHR rg_vk_present_mode;
/* One GPU submission at a time: defer the fence until before shared resources
 * are reused. The next CPU frame may execute while the GPU shades this one. */
static unsigned rg_vk_pending,rg_vk_sync_gpu;
static unsigned rg_vk_overlap_count;static double rg_vk_overlap_wait,rg_vk_overlap_gap,rg_vk_pending_since;
static VkResult rg_vk_finish_pending(void){
 if(!rg_vk_pending)return VK_SUCCESS;
 VkResult result=vkWaitForFences(vd,1,&rg_frame_fence,VK_TRUE,UINT64_MAX);
 if(result==VK_SUCCESS)rg_vk_pending=0;
 return result;
}
#ifdef RG_MULTIPASS
#define RG_MP_VKD(X) X(vkCreateImage) X(vkDestroyImage) X(vkGetImageMemoryRequirements) X(vkBindImageMemory) X(vkCmdCopyImage) X(vkCmdClearColorImage) X(vkCmdBlitImage)
#define RG_MP_DECL(fn) static PFN_##fn fn;
RG_MP_VKD(RG_MP_DECL)
#undef RG_MP_DECL
#include "multipass_v087.h"
#include "multipass_upload_v087.h"

#endif
static const char *crt_backend(void){
#ifdef RG_MULTIPASS
 if(crt_ok&&rg_mp_active)return "Vulkan Slang multipasse";
#endif
 return crt_ok?(RG_SLANG_MASK?"Vulkan Slang":"Vulkan interne"):crt_attempted?"CRT inactif (secours)":"Vulkan (initialisation)";}
static const char *crt_profile_name(unsigned m){
#ifdef RG_MULTIPASS
 if(m>=RG_MP_FIRST&&m<=RG_MP_LAST){if(rg_mp_failed&(1u<<m))return RG_SLANG_MASK&1?"EasyMode (fallback)":"CRT net (interne)";return rg_mp_name(m);}
#endif
 switch(m){
 case 1:return RG_SLANG_MASK&1?"EasyMode doux":"CRT doux (interne)";
 case 2:return RG_SLANG_MASK&2?"Lottes RGB":"CRT RGB (interne)";
 case 3:return RG_SLANG_MASK&1?"EasyMode":"CRT net (interne)";
 case 4:return RG_SLANG_MASK&2?"Lottes Shadow Mask":"Shadow Mask (interne)";
 case 5:return RG_SLANG_MASK&2?"Lottes Courbe":"CRT Courbe (interne)";
 case 6:return RG_SLANG_MASK&4?"CRT Aperture":"CRT Glow (interne)";
 case 7:return RG_SLANG_MASK&8?"CRT Pi":"CRT leger (interne)";
 case 8:return RG_SLANG_MASK&16?"CRT NES Mini":"CRT Mini (interne)";
 default:return rg_crt_name(m);
 }
}
static LRESULT CALLBACK crt_wndproc(HWND w,UINT m,WPARAM a,LPARAM b){if(m==WM_ERASEBKGND)return 1;return DefWindowProcA(w,m,a,b);}
static void crt_hide(void){
#ifdef RG_MULTIPASS
 if(!menu.crt&&rg_mp_chain)rg_mp_release();
#endif
 if(crt_hwnd&&IsWindowVisible(crt_hwnd))ShowWindow(crt_hwnd,SW_HIDE);}

static void vk_swap_close(void){
 rg_vk_last_frame=0;if(!vd){rg_vk_pending=0;return;}if(vkDeviceWaitIdle)vkDeviceWaitIdle(vd);rg_vk_pending=0;
#ifdef RG_MULTIPASS
 rg_mp_release();
#endif
 for(unsigned i=0;i<RG_VK_MAX_IMAGES;i++){if(vdone[i]&&vkDestroySemaphore)vkDestroySemaphore(vd,vdone[i],NULL);vdone[i]=VK_NULL_HANDLE;}
 if(vsc&&vkDestroySwapchainKHR)vkDestroySwapchainKHR(vd,vsc,NULL);vsc=VK_NULL_HANDLE;vcount=0;
 if(vout&&vkDestroyBuffer)vkDestroyBuffer(vd,vout,NULL);vout=VK_NULL_HANDLE;if(vmout&&vkFreeMemory)vkFreeMemory(vd,vmout,NULL);vmout=VK_NULL_HANDLE;
}
static void crt_close(void){
 crt_hide();if(vd){vk_swap_close();if(vmap&&vkUnmapMemory)vkUnmapMemory(vd,vmin);vmap=NULL;
 if(rg_frame_fence&&vkDestroyFence)vkDestroyFence(vd,rg_frame_fence,NULL);rg_frame_fence=VK_NULL_HANDLE;if(vgpu&&vkDestroyBuffer)vkDestroyBuffer(vd,vgpu,NULL);vgpu=VK_NULL_HANDLE;if(vmgpu&&vkFreeMemory)vkFreeMemory(vd,vmgpu,NULL);vmgpu=VK_NULL_HANDLE;
 if(vin&&vkDestroyBuffer)vkDestroyBuffer(vd,vin,NULL);if(vmin&&vkFreeMemory)vkFreeMemory(vd,vmin,NULL);
 
#ifdef RG_MULTIPASS
 
#endif
 if(vready&&vkDestroySemaphore)vkDestroySemaphore(vd,vready,NULL);if(vcp&&vkDestroyCommandPool)vkDestroyCommandPool(vd,vcp,NULL);if(vpool&&vkDestroyDescriptorPool)vkDestroyDescriptorPool(vd,vpool,NULL);for(unsigned i=0;i<12;i++){if(rg_mode_pipelines[i]&&vkDestroyPipeline)vkDestroyPipeline(vd,rg_mode_pipelines[i],NULL);rg_mode_pipelines[i]=VK_NULL_HANDLE;}rg_mode_failed=0;if(vpipe&&vkDestroyPipeline)vkDestroyPipeline(vd,vpipe,NULL);vpipe=VK_NULL_HANDLE;if(vpl&&vkDestroyPipelineLayout)vkDestroyPipelineLayout(vd,vpl,NULL);if(vlayout&&vkDestroyDescriptorSetLayout)vkDestroyDescriptorSetLayout(vd,vlayout,NULL);if(vkDestroyDevice)vkDestroyDevice(vd,NULL);vd=VK_NULL_HANDLE;
#ifdef RG_MULTIPASS
 rg_mp_filter_cmd=rg_mp_copy_cmd=VK_NULL_HANDLE;rg_mp_unload();
#endif
 }
 if(vs&&vkDestroySurfaceKHR)vkDestroySurfaceKHR(vi,vs,NULL);vs=VK_NULL_HANDLE;if(vi&&vkDestroyInstance)vkDestroyInstance(vi,NULL);vi=VK_NULL_HANDLE;
 if(crt_hwnd)DestroyWindow(crt_hwnd);crt_hwnd=NULL;if(vk_lib)FreeLibrary(vk_lib);vk_lib=NULL;crt_ok=0;
}
#define RG_VK_TRY(expr) do{VkResult result=(expr);if(result!=VK_SUCCESS){fprintf(stderr,"LIVE_VULKAN_ERROR %s = %d\n",#expr,(int)result);goto failed;}}while(0)
static int vk_buffer(VkDeviceSize size,VkBufferUsageFlags usage,VkMemoryPropertyFlags required,VkBuffer *buf,VkDeviceMemory *mem){
 VkBufferCreateInfo b={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=size,.usage=usage,.sharingMode=VK_SHARING_MODE_EXCLUSIVE};RG_VK_TRY(vkCreateBuffer(vd,&b,NULL,buf));VkMemoryRequirements req;vkGetBufferMemoryRequirements(vd,*buf,&req);VkPhysicalDeviceMemoryProperties props;vkGetPhysicalDeviceMemoryProperties(vp,&props);uint32_t t=0;for(;t<props.memoryTypeCount;t++)if((req.memoryTypeBits&(1u<<t))&&(props.memoryTypes[t].propertyFlags&required)==required)break;if(t==props.memoryTypeCount)return 0;
 if(required&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)fprintf(stderr,"LIVE_VULKAN_UPLOAD_MEMORY type=%u flags=0x%x cached=%u device_local=%u\n",t,(unsigned)props.memoryTypes[t].propertyFlags,(unsigned)!!(props.memoryTypes[t].propertyFlags&VK_MEMORY_PROPERTY_HOST_CACHED_BIT),(unsigned)!!(props.memoryTypes[t].propertyFlags&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT));
 VkMemoryAllocateInfo a={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=t};RG_VK_TRY(vkAllocateMemory(vd,&a,NULL,mem));RG_VK_TRY(vkBindBufferMemory(vd,*buf,*mem,0));return 1;failed:return 0;
}
/* Mode-specific SPIR-V specialization: identical arithmetic, dead branches removed by the driver. */
static double rg_vk_ms(void){LARGE_INTEGER t,f;QueryPerformanceCounter(&t);QueryPerformanceFrequency(&f);return 1000.0*(double)t.QuadPart/(double)f.QuadPart;}
static VkPipeline rg_vk_make_pipeline(uint32_t mode){
 VkShaderModule shader=VK_NULL_HANDLE;VkPipeline pipeline=VK_NULL_HANDLE;
 VkShaderModuleCreateInfo sm={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=sizeof rg_crt_spirv,.pCode=rg_crt_spirv};
 if(vkCreateShaderModule(vd,&sm,NULL,&shader)!=VK_SUCCESS)return VK_NULL_HANDLE;
 VkSpecializationMapEntry entry={.constantID=0,.offset=0,.size=sizeof mode};
 VkSpecializationInfo spec={.mapEntryCount=1,.pMapEntries=&entry,.dataSize=sizeof mode,.pData=&mode};
 VkComputePipelineCreateInfo cp={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,.stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=shader,.pName="main",.pSpecializationInfo=&spec},.layout=vpl};
 VkResult result=vkCreateComputePipelines(vd,VK_NULL_HANDLE,1,&cp,NULL,&pipeline);vkDestroyShaderModule(vd,shader,NULL);
 if(result!=VK_SUCCESS){if(pipeline)vkDestroyPipeline(vd,pipeline,NULL);return VK_NULL_HANDLE;}return pipeline;
}
static VkPipeline rg_vk_pipeline(unsigned mode){
 if(mode<12u && !(rg_mode_failed&(1u<<mode))){if(!rg_mode_pipelines[mode]){double t=rg_vk_ms();rg_mode_pipelines[mode]=rg_vk_make_pipeline(mode);fprintf(stderr,"LIVE_VULKAN_SPECIALIZATION mode=%u ok=%u compile_ms=%.3f\n",mode,rg_mode_pipelines[mode]!=VK_NULL_HANDLE,rg_vk_ms()-t);if(!rg_mode_pipelines[mode])rg_mode_failed|=1u<<mode;}if(rg_mode_pipelines[mode])return rg_mode_pipelines[mode];}
 if(!vpipe)vpipe=rg_vk_make_pipeline(UINT32_MAX);return vpipe;
}
typedef struct {unsigned frames;double acquire,upload,record,submit,present,fence,max;} RGVkTiming;
static RGVkTiming rg_vk_timing[17];
static void rg_vk_timing_add(unsigned mode,double a,double u,double r,double s,double p,double f){if(mode>=17)return;RGVkTiming *t=&rg_vk_timing[mode];t->frames++;t->acquire+=a;t->upload+=u;t->record+=r;t->submit+=s;t->present+=p;t->fence+=f;double total=a+u+r+s+p+f;if(total>t->max)t->max=total;if(t->frames==1||t->frames%120==0)fprintf(stderr,"LIVE_VULKAN_TIMING mode=%u frames=%u acquire_ms=%.3f upload_ms=%.3f record_ms=%.3f submit_ms=%.3f present_ms=%.3f fence_ms=%.3f max_ms=%.3f\n",mode,t->frames,t->acquire/t->frames,t->upload/t->frames,t->record/t->frames,t->submit/t->frames,t->present/t->frames,t->fence/t->frames,t->max);}
static int crt_init(HWND parent){
 if(crt_attempted)return crt_ok;crt_attempted=1;VkShaderModule shader=VK_NULL_HANDLE;
 vk_lib=LoadLibraryA("vulkan-1.dll");if(!vk_lib)goto failed;FARPROC fn=GetProcAddress(vk_lib,"vkGetInstanceProcAddr");if(!fn)goto failed;memcpy(&vkGetInstanceProcAddr,&fn,sizeof vkGetInstanceProcAddr);
 vkCreateInstance=(PFN_vkCreateInstance)vkGetInstanceProcAddr(NULL,"vkCreateInstance");if(!vkCreateInstance)goto failed;
 uint32_t api=VK_API_VERSION_1_0;
#ifdef RG_MULTIPASS
 PFN_vkEnumerateInstanceVersion version=(PFN_vkEnumerateInstanceVersion)vkGetInstanceProcAddr(NULL,"vkEnumerateInstanceVersion");
 if(menu.shader_mask&&version&&version(&rg_mp_loader_version)==VK_SUCCESS&&rg_mp_loader_version>=VK_API_VERSION_1_1)api=rg_mp_loader_version>=VK_API_VERSION_1_3?VK_API_VERSION_1_3:rg_mp_loader_version;
#endif
 const char *ie[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_WIN32_SURFACE_EXTENSION_NAME};VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="Run and Gun Recomp",.apiVersion=api};VkInstanceCreateInfo ci={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app,.enabledExtensionCount=2,.ppEnabledExtensionNames=ie};RG_VK_TRY(vkCreateInstance(&ci,NULL,&vi));
 #define RG_LOAD_I(f) f=(PFN_##f)vkGetInstanceProcAddr(vi,#f);if(!f)goto failed;
 RG_VKI(RG_LOAD_I)
 #undef RG_LOAD_I
 WNDCLASSA wc={0};wc.lpfnWndProc=crt_wndproc;wc.hInstance=GetModuleHandleA(NULL);wc.lpszClassName="RunGunVulkan071";if(!RegisterClassA(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)goto failed;
 crt_hwnd=CreateWindowExA(WS_EX_NOPARENTNOTIFY,wc.lpszClassName,"",WS_CHILD|WS_DISABLED|WS_CLIPSIBLINGS,0,0,1,1,parent,NULL,wc.hInstance,NULL);if(!crt_hwnd)goto failed;
 VkWin32SurfaceCreateInfoKHR surface={.sType=VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR,.hinstance=wc.hInstance,.hwnd=crt_hwnd};RG_VK_TRY(vkCreateWin32SurfaceKHR(vi,&surface,NULL,&vs));
 VkPhysicalDevice devices[32];uint32_t n=32;VkResult en=vkEnumeratePhysicalDevices(vi,&n,devices);if((en!=VK_SUCCESS&&en!=VK_INCOMPLETE)||!n)goto failed;int best=-1;
 for(uint32_t i=0;i<n;i++){VkPhysicalDeviceProperties props;vkGetPhysicalDeviceProperties(devices[i],&props);fprintf(stderr,"LIVE_VULKAN_ADAPTER index=%u name=%s vendor=%04x device=%04x type=%u api=%u driver=%u\n",i,props.deviceName,props.vendorID,props.deviceID,props.deviceType,props.apiVersion,props.driverVersion);VkQueueFamilyProperties fam[64];uint32_t nf=64;vkGetPhysicalDeviceQueueFamilyProperties(devices[i],&nf,fam);for(uint32_t j=0;j<nf;j++){VkBool32 supported=0;if(vkGetPhysicalDeviceSurfaceSupportKHR(devices[i],j,vs,&supported)!=VK_SUCCESS||!supported||!(fam[j].queueFlags&VK_QUEUE_COMPUTE_BIT)||!(fam[j].queueFlags&VK_QUEUE_GRAPHICS_BIT))continue;int score=props.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU?2:props.deviceType==VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU?1:0;if(score>best){best=score;vp=devices[i];vfamily=j;}break;}}
 if(best<0)goto failed;float priority=1.0f;const char *de[]={VK_KHR_SWAPCHAIN_EXTENSION_NAME};VkDeviceQueueCreateInfo q={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=vfamily,.queueCount=1,.pQueuePriorities=&priority};VkDeviceCreateInfo dc={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.queueCreateInfoCount=1,.pQueueCreateInfos=&q,.enabledExtensionCount=1,.ppEnabledExtensionNames=de};
#ifdef RG_MULTIPASS
 /* Core Vulkan 1.3 feature, explicitly queried and enabled. Older GPUs keep the render-pass backend. */
 VkPhysicalDeviceDynamicRenderingFeatures dyn={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES};
 VkPhysicalDeviceProperties selected;vkGetPhysicalDeviceProperties(vp,&selected);
 if(api>=VK_API_VERSION_1_3&&selected.apiVersion>=VK_API_VERSION_1_3){PFN_vkGetPhysicalDeviceFeatures2 get_features=(PFN_vkGetPhysicalDeviceFeatures2)vkGetInstanceProcAddr(vi,"vkGetPhysicalDeviceFeatures2");if(get_features){VkPhysicalDeviceFeatures2 f={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&dyn};get_features(vp,&f);if(dyn.dynamicRendering){dc.pNext=&dyn;rg_mp_dynamic=1;}}}
#endif
 RG_VK_TRY(vkCreateDevice(vp,&dc,NULL,&vd));
 #define RG_LOAD_D(f) f=(PFN_##f)vkGetDeviceProcAddr(vd,#f);if(!f)goto failed;
 RG_VKD(RG_LOAD_D)
#ifdef RG_MULTIPASS
 RG_MP_VKD(RG_LOAD_D)

#endif
 VkFenceCreateInfo fence_info={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};RG_VK_TRY(vkCreateFence(vd,&fence_info,NULL,&rg_frame_fence));
 #undef RG_LOAD_D
 vkGetDeviceQueue(vd,vfamily,0,&vq);if(!vk_buffer((VkDeviceSize)RG_HD_MAX_PIXELS*4,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,&vin,&vmin))goto failed;RG_VK_TRY(vkMapMemory(vd,vmin,0,VK_WHOLE_SIZE,0,&vmap));
 VkPhysicalDeviceProperties gpu_props;vkGetPhysicalDeviceProperties(vp,&gpu_props);if(gpu_props.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU){if(!vk_buffer((VkDeviceSize)RG_HD_MAX_PIXELS*4,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,&vgpu,&vmgpu)){if(vgpu)vkDestroyBuffer(vd,vgpu,NULL);if(vmgpu)vkFreeMemory(vd,vmgpu,NULL);vgpu=VK_NULL_HANDLE;vmgpu=VK_NULL_HANDLE;}}fprintf(stderr,"LIVE_VULKAN_SOURCE_VRAM %u\n",vgpu!=VK_NULL_HANDLE);
 VkDescriptorSetLayoutBinding bindings[2]={{.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT},{.binding=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT}};VkDescriptorSetLayoutCreateInfo dl={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=2,.pBindings=bindings};RG_VK_TRY(vkCreateDescriptorSetLayout(vd,&dl,NULL,&vlayout));VkPushConstantRange pc={.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT,.size=56};VkPipelineLayoutCreateInfo pl={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&vlayout,.pushConstantRangeCount=1,.pPushConstantRanges=&pc};RG_VK_TRY(vkCreatePipelineLayout(vd,&pl,NULL,&vpl));
 /* Pipelines are built on demand for the selected effect. */
 VkDescriptorPoolSize ps={.type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.descriptorCount=2};VkDescriptorPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=1,.pPoolSizes=&ps};RG_VK_TRY(vkCreateDescriptorPool(vd,&pool,NULL,&vpool));VkDescriptorSetAllocateInfo da={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=vpool,.descriptorSetCount=1,.pSetLayouts=&vlayout};RG_VK_TRY(vkAllocateDescriptorSets(vd,&da,&vset));
 VkCommandPoolCreateInfo cpool={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,.queueFamilyIndex=vfamily};RG_VK_TRY(vkCreateCommandPool(vd,&cpool,NULL,&vcp));VkCommandBufferAllocateInfo ca={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=vcp,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};RG_VK_TRY(vkAllocateCommandBuffers(vd,&ca,&vcmd));VkSemaphoreCreateInfo se={.sType=VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};RG_VK_TRY(vkCreateSemaphore(vd,&se,NULL,&vready));
 VkPhysicalDeviceProperties prop;vkGetPhysicalDeviceProperties(vp,&prop);fprintf(stderr,"LIVE_VULKAN_GPU %s slang=%d\n",prop.deviceName,RG_SLANG_MASK);rg_vk_sync_gpu=envnum("RUNGUN_SYNC_GPU",0)!=0;fprintf(stderr,"LIVE_VULKAN_OVERLAP enabled=%u max_inflight=1\n",!rg_vk_sync_gpu);crt_ok=1;return 1;
failed:if(shader&&vkDestroyShaderModule)vkDestroyShaderModule(vd,shader,NULL);fputs("LIVE_VULKAN unavailable; original image fallback\n",stderr);crt_close();return 0;
}
static int vk_swap_open(int w,int h){
 vk_swap_close();VkSurfaceCapabilitiesKHR cap;RG_VK_TRY(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(vp,vs,&cap));if(!(cap.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT))goto failed;
 VkSurfaceFormatKHR formats[128];uint32_t nf=128;RG_VK_TRY(vkGetPhysicalDeviceSurfaceFormatsKHR(vp,vs,&nf,formats));VkSurfaceFormatKHR fmt={0};int found=0;for(uint32_t i=0;i<nf;i++)if(formats[i].colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR&&(formats[i].format==VK_FORMAT_B8G8R8A8_UNORM||formats[i].format==VK_FORMAT_R8G8B8A8_UNORM)){fmt=formats[i];found=1;if(fmt.format==VK_FORMAT_B8G8R8A8_UNORM)break;}if(!found)for(uint32_t i=0;i<nf;i++)if(formats[i].colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR&&(formats[i].format==VK_FORMAT_B8G8R8A8_SRGB||formats[i].format==VK_FORMAT_R8G8B8A8_SRGB||formats[i].format==VK_FORMAT_UNDEFINED)){fmt=formats[i];if(fmt.format==VK_FORMAT_UNDEFINED)fmt.format=VK_FORMAT_B8G8R8A8_UNORM;found=1;break;}if(!found)goto failed;vrgba=fmt.format==VK_FORMAT_R8G8B8A8_UNORM||fmt.format==VK_FORMAT_R8G8B8A8_SRGB;
#ifdef RG_MULTIPASS
 rg_mp_swap_format=fmt.format;VkFormatProperties fp;vkGetPhysicalDeviceFormatProperties(vp,fmt.format,&fp);rg_mp_can_blit=(fp.optimalTilingFeatures&(VK_FORMAT_FEATURE_BLIT_SRC_BIT|VK_FORMAT_FEATURE_BLIT_DST_BIT))==(VK_FORMAT_FEATURE_BLIT_SRC_BIT|VK_FORMAT_FEATURE_BLIT_DST_BIT);rg_mp_linear_blit=!!(fp.optimalTilingFeatures&VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT);fprintf(stderr,"LIVE_MULTIPASS_BLIT supported=%u linear=%u\n",rg_mp_can_blit,rg_mp_linear_blit);
#endif
 vextent=cap.currentExtent;if(vextent.width==UINT32_MAX){vextent.width=(uint32_t)w;vextent.height=(uint32_t)h;}if(!vextent.width||!vextent.height||vextent.width!=(uint32_t)w||vextent.height!=(uint32_t)h)return -1;
 VkPhysicalDeviceProperties props;vkGetPhysicalDeviceProperties(vp,&props);VkDeviceSize size=(VkDeviceSize)vextent.width*vextent.height*4;if(size>props.limits.maxStorageBufferRange)goto failed;
 VkPresentModeKHR modes[32];uint32_t nm=32;int immediate=0,mailbox=0;VkResult pm=vkGetPhysicalDeviceSurfacePresentModesKHR(vp,vs,&nm,modes);if(pm==VK_SUCCESS||pm==VK_INCOMPLETE){for(uint32_t i=0;i<nm;i++){immediate|=modes[i]==VK_PRESENT_MODE_IMMEDIATE_KHR;mailbox|=modes[i]==VK_PRESENT_MODE_MAILBOX_KHR;}}VkPresentModeKHR present=(VkPresentModeKHR)rg_present_choice(menu.vsync,immediate,mailbox);
 uint32_t count=cap.minImageCount+1;if(cap.maxImageCount&&count>cap.maxImageCount)count=cap.maxImageCount;VkCompositeAlphaFlagBitsKHR alpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;if(!(cap.supportedCompositeAlpha&alpha))alpha=(VkCompositeAlphaFlagBitsKHR)(cap.supportedCompositeAlpha&(~cap.supportedCompositeAlpha+1u));
 VkSwapchainCreateInfoKHR sc={.sType=VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,.surface=vs,.minImageCount=count,.imageFormat=fmt.format,.imageColorSpace=fmt.colorSpace,.imageExtent=vextent,.imageArrayLayers=1,.imageUsage=VK_IMAGE_USAGE_TRANSFER_DST_BIT,.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE,.preTransform=cap.currentTransform,.compositeAlpha=alpha,.presentMode=present,.clipped=VK_TRUE};RG_VK_TRY(vkCreateSwapchainKHR(vd,&sc,NULL,&vsc));vcount=RG_VK_MAX_IMAGES;RG_VK_TRY(vkGetSwapchainImagesKHR(vd,vsc,&vcount,vimages));
 if(!vk_buffer(size,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,&vout,&vmout))goto failed;
 VkDescriptorBufferInfo bi[2]={{vgpu?vgpu:vin,0,(VkDeviceSize)RG_HD_MAX_PIXELS*4},{vout,0,size}};VkWriteDescriptorSet ds[2]={{.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=vset,.dstBinding=0,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&bi[0]},{.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=vset,.dstBinding=1,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&bi[1]}};vkUpdateDescriptorSets(vd,2,ds,0,NULL);
 VkSemaphoreCreateInfo se={.sType=VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};for(uint32_t i=0;i<vcount;i++)RG_VK_TRY(vkCreateSemaphore(vd,&se,NULL,&vdone[i]));rg_vk_swap_pref=menu.vsync;rg_vk_present_mode=present;fprintf(stderr,"LIVE_VULKAN_SWAPCHAIN %ux%u present=%d requested_vsync=%u\n",vextent.width,vextent.height,(int)present,menu.vsync);return 1;
failed:vk_swap_close();return 0;
}
static int crt_present(HWND parent,int w,int h,RGDisplayRect rect,const uint8_t *src,unsigned sw,unsigned vw,unsigned sh,unsigned mode,unsigned strength,unsigned scale,unsigned grid,const uint32_t *packed){
 if(!src||!sw||!vw||!sh||vw>sw||scale<1||scale>RG_HD_MAX_SCALE||sw%scale||vw%scale||sh%scale||grid>1||(size_t)sw*sh>RG_HD_MAX_PIXELS)return 0;
 if(!crt_init(parent))return 0;if(w<=0||h<=0||IsIconic(parent))return 0;
 RECT client;GetClientRect(crt_hwnd,&client);if(client.right!=w||client.bottom!=h||!IsWindowVisible(crt_hwnd))if(!SetWindowPos(crt_hwnd,HWND_TOP,0,0,w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW))goto failed;
 if(!vsc||vextent.width!=(uint32_t)w||vextent.height!=(uint32_t)h||rg_vk_swap_pref!=menu.vsync){int opened=vk_swap_open(w,h);if(opened<0)return 0;if(!opened)goto failed;}
 /* Drain BEFORE any reuse of mapped upload memory, acquire semaphore, command
  * buffers or librashader chain. No second GPU submission is ever in flight. */
 double prior_fence_ms=0.0;
 if(rg_vk_pending){double t=rg_vk_ms();double gap=t-rg_vk_pending_since;
  rg_audio_host_pump();t=rg_vk_ms();RG_VK_TRY(rg_vk_finish_pending());prior_fence_ms=rg_vk_ms()-t;
  rg_vk_overlap_count++;rg_vk_overlap_gap+=gap;rg_vk_overlap_wait+=prior_fence_ms;
  if(rg_vk_overlap_count==1||rg_vk_overlap_count%120==0)fprintf(stderr,"LIVE_VULKAN_OVERLAP frames=%u cpu_gap_ms=%.3f deferred_wait_ms=%.3f\n",rg_vk_overlap_count,rg_vk_overlap_gap/rg_vk_overlap_count,rg_vk_overlap_wait/rg_vk_overlap_count);
 }
 VkCommandBuffer submitted[3]={vcmd,VK_NULL_HANDLE,VK_NULL_HANDLE};uint32_t submit_count=1;
#ifdef RG_MULTIPASS
 double mp_start=rg_mp_clock_ms();RGMPPerf mp_perf={0};unsigned external_mode=mode;rg_mp_active=0;RGMPImages *mp=NULL;
 if(mode>=RG_MP_FIRST){if(rect.x>=0&&rect.y>=0&&rect.w>0&&rect.h>0&&rect.x+rect.w<=w&&rect.y+rect.h<=h){unsigned ow=(unsigned)rect.w,oh=(unsigned)rect.h;if(rg_mp_can_blit)rg_mp_output_size(menu.mp_cap,&ow,&oh);mp=rg_mp_prepare(mode,vw,sh,ow,oh);}mode=3;if(!strength)strength=70;}
 else if(rg_mp_chain)rg_mp_release();
 mp_perf.prepare=rg_mp_clock_ms()-mp_start;mp_start=rg_mp_clock_ms();
#endif
 unsigned timing_mode=mode;
#ifdef RG_MULTIPASS
 timing_mode=external_mode;
#endif
 double ta=rg_vk_ms();uint32_t index;VkResult ar=vkAcquireNextImageKHR(vd,vsc,rg_vk_present_mode==VK_PRESENT_MODE_FIFO_KHR?25000000u:10000000u,vready,VK_NULL_HANDLE,&index);if(ar==VK_ERROR_OUT_OF_DATE_KHR){vk_swap_close();return 0;}if(ar==VK_TIMEOUT||ar==VK_NOT_READY){if(++rg_vk_acquire_timeouts==1||rg_vk_acquire_timeouts%120==0)fprintf(stderr,"LIVE_VULKAN_ACQUIRE_TIMEOUT count=%u\n",rg_vk_acquire_timeouts);return rg_vk_last_frame&&!menu.open;}if(ar!=VK_SUCCESS&&ar!=VK_SUBOPTIMAL_KHR)goto failed;
 double tb=rg_vk_ms();uint32_t *pixels_vk=vmap;
#ifdef RG_MULTIPASS
 mp_perf.acquire=rg_mp_clock_ms()-mp_start;mp_start=rg_mp_clock_ms();
 if(mp)rg_mp_upload_opaque(pixels_vk,src,packed,(size_t)sw*sh);
 else
#endif
 {if(packed)memcpy(pixels_vk,packed,(size_t)sw*sh*4);else rg_pack_pixels(pixels_vk,src,(size_t)sw*sh,0);}
 double tc=rg_vk_ms();
#ifdef RG_MULTIPASS
 mp_perf.upload=rg_mp_clock_ms()-mp_start;mp_start=rg_mp_clock_ms();
 if(mp&&rg_mp_record(mp,external_mode,sw,index,rect,submitted)){submit_count=3;mp_perf.record=rg_mp_clock_ms()-mp_start;mp_perf.library=rg_mp_library_ms;}
#endif
 if(submit_count==1){
 VkPipeline selected_pipeline=rg_vk_pipeline(mode);if(!selected_pipeline)goto failed;
 uint32_t settings[14]={(uint32_t)w,(uint32_t)h,sw,vw,sh,(uint32_t)rect.x,(uint32_t)rect.y,(uint32_t)rect.w,(uint32_t)rect.h,mode,strength,vrgba,scale,grid};
 RG_VK_TRY(vkResetCommandBuffer(vcmd,0));VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};RG_VK_TRY(vkBeginCommandBuffer(vcmd,&begin));if(vgpu){VkBufferCopy upload={.size=(VkDeviceSize)sw*sh*4};vkCmdCopyBuffer(vcmd,vin,vgpu,1,&upload);VkMemoryBarrier ready={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_SHADER_READ_BIT};vkCmdPipelineBarrier(vcmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&ready,0,NULL,0,NULL);}vkCmdBindPipeline(vcmd,VK_PIPELINE_BIND_POINT_COMPUTE,selected_pipeline);vkCmdBindDescriptorSets(vcmd,VK_PIPELINE_BIND_POINT_COMPUTE,vpl,0,1,&vset,0,NULL);vkCmdPushConstants(vcmd,vpl,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof settings,settings);vkCmdDispatch(vcmd,((uint32_t)w+7)/8,((uint32_t)h+7)/8,1);
 VkMemoryBarrier memory={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT};VkImageMemoryBarrier img={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=vimages[index],.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};vkCmdPipelineBarrier(vcmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,1,&memory,0,NULL,1,&img);
 VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={(uint32_t)w,(uint32_t)h,1}};vkCmdCopyBufferToImage(vcmd,vout,vimages[index],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);img.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;img.dstAccessMask=0;img.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;img.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;vkCmdPipelineBarrier(vcmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,NULL,0,NULL,1,&img);RG_VK_TRY(vkEndCommandBuffer(vcmd));}
 VkPipelineStageFlags stage=VK_PIPELINE_STAGE_TRANSFER_BIT;VkSubmitInfo sub={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.waitSemaphoreCount=1,.pWaitSemaphores=&vready,.pWaitDstStageMask=&stage,.commandBufferCount=submit_count,.pCommandBuffers=submitted,.signalSemaphoreCount=1,.pSignalSemaphores=&vdone[index]};VkFence submit_fence=rg_frame_fence;RG_VK_TRY(vkResetFences(vd,1,&rg_frame_fence));
#ifdef RG_MULTIPASS
 double mp_wait_start=rg_mp_clock_ms();
#endif
 double td=rg_vk_ms();RG_VK_TRY(vkQueueSubmit(vq,1,&sub,submit_fence));rg_vk_pending=1;double te=rg_vk_ms();VkPresentInfoKHR pr={.sType=VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,.waitSemaphoreCount=1,.pWaitSemaphores=&vdone[index],.swapchainCount=1,.pSwapchains=&vsc,.pImageIndices=&index};VkResult pres=vkQueuePresentKHR(vq,&pr);double tf=rg_vk_ms();
 /* Only multipass gameplay uses overlap; menu preview and classic CRT remain
  * synchronous. Swapchain recreation and teardown still drain the device. */
 if(submit_count!=3||menu.open||rg_vk_sync_gpu){RG_VK_TRY(rg_vk_finish_pending());}
 else rg_vk_pending_since=tf;
 double fence_ms=prior_fence_ms+rg_vk_ms()-tf;
#ifdef RG_MULTIPASS
 if(submit_count==3){mp_perf.wait=prior_fence_ms+rg_mp_clock_ms()-mp_wait_start;rg_mp_perf(external_mode,mp_perf);}
#endif
 rg_vk_timing_add(timing_mode,tb-ta,tc-tb,td-tc,te-td,tf-te,fence_ms);if(pres==VK_ERROR_OUT_OF_DATE_KHR||pres==VK_SUBOPTIMAL_KHR){vk_swap_close();return 1;}if(pres!=VK_SUCCESS)goto failed;rg_vk_last_frame=1;return 1;
failed:fputs("LIVE_VULKAN presentation failed; original image fallback\n",stderr);crt_close();return 0;
}
#undef RG_VK_TRY
#else
static const char *crt_backend(void){return "CRT inactif (secours)";}
static const char *crt_profile_name(unsigned m){return rg_crt_name(m);}
static void crt_hide(void){}static void crt_close(void){}
static int crt_present(HWND p,int w,int h,RGDisplayRect r,const uint8_t *s,unsigned sw,unsigned vw,unsigned sh,unsigned m,unsigned a,unsigned scale,unsigned grid,const uint32_t *packed){(void)scale;(void)grid;(void)packed;(void)p;(void)w;(void)h;(void)r;(void)s;(void)sw;(void)vw;(void)sh;(void)m;(void)a;return 0;}
#endif
#endif
