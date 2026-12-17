/* Offscreen Vulkan filters on SDL's graphics queue. Own all resources except
   the device, instance and queue. Share the final image directly with SDL. */
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#define LIBRA_RUNTIME_VULKAN
#include "librashader.h"
#include "crt_spirv_v075.h"

#define CHECK(expr) do{VkResult r_=(expr);if(r_!=VK_SUCCESS){fprintf(stderr,"CRT %s: %d\n",#expr,r_);return 0;}}while(0)
#define COLOR VK_FORMAT_B8G8R8A8_UNORM
typedef struct {VkBuffer buf;VkDeviceMemory mem;uint32_t *ptr;} Buffer;
typedef struct {VkImage handle;VkDeviceMemory mem;unsigned w,h;} Image;
static VkInstance instance;
static VkDevice dev;
static VkPhysicalDevice gpu;
static VkQueue queue;
static VkCommandPool pool;
static VkCommandBuffer cmd;
static VkFence fence;
static VkDescriptorPool descriptors;
static VkDescriptorSetLayout layout;
static VkDescriptorSet set;
static VkPipelineLayout pl;
static VkShaderModule shader;
static VkPipeline pipeline;
static Buffer buffers[2];
static Image images[2];
static SDL_Texture *view;
static VkDeviceSize capacity;
static libra_vk_filter_chain_t chain;
static unsigned active,frames;
static const char *names[]={"geom-deluxe","guest-advanced","guest-advanced-hd","guest-advanced-ntsc","royale"};

static int libra_ok(libra_error_t error){
 if(!error)return 1;
 libra_error_print(error);libra_error_free(&error);return 0;
}
static void release_images(void){
 if(view){
  vkQueueWaitIdle(queue);
  SDL_DestroyTexture(view);view=NULL;
 }
 for(int i=0;i<2;i++){
  vkDestroyImage(dev,images[i].handle,NULL);vkFreeMemory(dev,images[i].mem,NULL);
  images[i]=(Image){0};
 }
}
static void release_filter(void){
 if(chain){libra_ok(libra_vk_filter_chain_free(&chain));chain=NULL;}
 if(pipeline){vkDestroyPipeline(dev,pipeline,NULL);pipeline=NULL;}
 release_images();active=frames=0;
}
void crt_shutdown(void){
 if(!dev)return;
 vkDeviceWaitIdle(dev);
 vkDestroyCommandPool(dev,pool,NULL);
 release_filter();
 vkDestroyFence(dev,fence,NULL);
 vkDestroyShaderModule(dev,shader,NULL);
 vkDestroyPipelineLayout(dev,pl,NULL);
 vkDestroyDescriptorPool(dev,descriptors,NULL);
 vkDestroyDescriptorSetLayout(dev,layout,NULL);
 for(int i=0;i<2;i++){
  if(buffers[i].ptr)vkUnmapMemory(dev,buffers[i].mem);
  vkDestroyBuffer(dev,buffers[i].buf,NULL);vkFreeMemory(dev,buffers[i].mem,NULL);
 }
 dev=NULL;
}
static int allocate(VkMemoryRequirements req,unsigned flags,VkDeviceMemory *mem){
 VkPhysicalDeviceMemoryProperties props;
 vkGetPhysicalDeviceMemoryProperties(gpu,&props);
 for(unsigned i=0;i<props.memoryTypeCount;i++){
  if((req.memoryTypeBits&(1u<<i))&&(props.memoryTypes[i].propertyFlags&flags)==flags){
   VkMemoryAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=i};
   if(vkAllocateMemory(dev,&ai,NULL,mem)==VK_SUCCESS)return 1;
  }
 }
 return 0;
}
static int init(SDL_Renderer *renderer){
 SDL_PropertiesID props=SDL_GetRendererProperties(renderer);
 instance=SDL_GetPointerProperty(props,SDL_PROP_RENDERER_VULKAN_INSTANCE_POINTER,NULL);
 gpu=SDL_GetPointerProperty(props,SDL_PROP_RENDERER_VULKAN_PHYSICAL_DEVICE_POINTER,NULL);
 int family=SDL_GetNumberProperty(props,SDL_PROP_RENDERER_VULKAN_GRAPHICS_QUEUE_FAMILY_INDEX_NUMBER,-1);
 if(!instance||!gpu||family<0)return 0;
 dev=SDL_GetPointerProperty(props,SDL_PROP_RENDERER_VULKAN_DEVICE_POINTER,NULL);
 if(!dev)return 0;
 vkGetDeviceQueue(dev,family,0,&queue);
 VkCommandPoolCreateInfo pc={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,.queueFamilyIndex=family};
 CHECK(vkCreateCommandPool(dev,&pc,NULL,&pool));
 VkCommandBufferAllocateInfo ca={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=pool,.commandBufferCount=1};
 CHECK(vkAllocateCommandBuffers(dev,&ca,&cmd));
 VkFenceCreateInfo fc={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
 CHECK(vkCreateFence(dev,&fc,NULL,&fence));
 VkDescriptorSetLayoutBinding bindings[2];
 for(int i=0;i<2;i++){
  if(i==0){
   Buffer *b=&buffers[0];
   VkBufferCreateInfo bc={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=1920*1080*4,
    .usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
   CHECK(vkCreateBuffer(dev,&bc,NULL,&b->buf));
   VkMemoryRequirements req;vkGetBufferMemoryRequirements(dev,b->buf,&req);
   if(!allocate(req,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,&b->mem))return 0;
   CHECK(vkBindBufferMemory(dev,b->buf,b->mem,0));
   CHECK(vkMapMemory(dev,b->mem,0,VK_WHOLE_SIZE,0,(void **)&b->ptr));
  }
  bindings[i]=(VkDescriptorSetLayoutBinding){i,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL};
 }
 VkDescriptorSetLayoutCreateInfo lc={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=2,.pBindings=bindings};
 CHECK(vkCreateDescriptorSetLayout(dev,&lc,NULL,&layout));
 VkDescriptorPoolSize size={VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,2};
 VkDescriptorPoolCreateInfo dc={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=1,.pPoolSizes=&size};
 CHECK(vkCreateDescriptorPool(dev,&dc,NULL,&descriptors));
 VkDescriptorSetAllocateInfo da={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=descriptors,.descriptorSetCount=1,.pSetLayouts=&layout};
 CHECK(vkAllocateDescriptorSets(dev,&da,&set));
 {
  VkDescriptorBufferInfo bi={buffers[0].buf,0,VK_WHOLE_SIZE};
  VkWriteDescriptorSet write={.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=set,.dstBinding=0,
    .descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&bi};
  vkUpdateDescriptorSets(dev,1,&write,0,NULL);
 }
 VkPushConstantRange range={VK_SHADER_STAGE_COMPUTE_BIT,0,14*4};
 VkPipelineLayoutCreateInfo plc={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&layout,.pushConstantRangeCount=1,.pPushConstantRanges=&range};
 CHECK(vkCreatePipelineLayout(dev,&plc,NULL,&pl));
 VkShaderModuleCreateInfo sc={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=sizeof rg_crt_spirv,.pCode=rg_crt_spirv};
 CHECK(vkCreateShaderModule(dev,&sc,NULL,&shader));
 return 1;
}
/* Compute profiles write a device-local storage buffer. Grow only when
   necessary, and never copy the filtered frame back through system RAM. */
static int ensure_output(VkDeviceSize bytes){
 if(capacity>=bytes)return 1;
 VkPhysicalDeviceProperties props;vkGetPhysicalDeviceProperties(gpu,&props);
 if(bytes>props.limits.maxStorageBufferRange)return 0;
 Buffer *b=&buffers[1];
 vkDestroyBuffer(dev,b->buf,NULL);vkFreeMemory(dev,b->mem,NULL);
 *b=(Buffer){0};capacity=0;
 VkBufferCreateInfo bc={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=bytes,
  .usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
 CHECK(vkCreateBuffer(dev,&bc,NULL,&b->buf));
 VkMemoryRequirements req;vkGetBufferMemoryRequirements(dev,b->buf,&req);
 if(!allocate(req,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,&b->mem))return 0;
 CHECK(vkBindBufferMemory(dev,b->buf,b->mem,0));
 VkDescriptorBufferInfo bi={b->buf,0,bytes};
 VkWriteDescriptorSet write={.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=set,.dstBinding=1,
   .descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&bi};
 vkUpdateDescriptorSets(dev,1,&write,0,NULL);capacity=bytes;return 1;
}
static int select_filter(unsigned id){
 if(id==active)return 1;
 release_filter();
 if(id<12){
  VkSpecializationMapEntry entry={0,0,sizeof id};
  VkSpecializationInfo spec={1,&entry,sizeof id,&id};
  VkComputePipelineCreateInfo pc={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,.layout=pl,
   .stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=shader,.pName="main",.pSpecializationInfo=&spec}};
  CHECK(vkCreateComputePipelines(dev,NULL,1,&pc,NULL,&pipeline));
 }else{
  char path[4096];snprintf(path,sizeof path,"%scrt/presets/crt/crt-%s.slangp",SDL_GetBasePath(),names[id-12]);
  libra_shader_preset_t preset=NULL;
  if(!libra_ok(libra_preset_create(path,&preset)))return 0;
  struct libra_device_vk_t device={.instance=instance,.physical_device=gpu,.device=dev,.queue=queue,.entry=vkGetInstanceProcAddr};
  struct filter_chain_vk_opt_t opt={.version=5,.frames_in_flight=1,.disable_cache=true};
  if(!libra_ok(libra_vk_filter_chain_create(&preset,device,&opt,&chain)))return 0;
 }
 active=id;fprintf(stderr,"CRT ready: %u\n",id);return 1;
}
static int make_image(Image *im,unsigned w,unsigned h){
 VkImageCreateInfo ci={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.imageType=VK_IMAGE_TYPE_2D,.format=COLOR,
  .extent={w,h,1},.mipLevels=1,.arrayLayers=1,.samples=VK_SAMPLE_COUNT_1_BIT,
  .usage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT};
 CHECK(vkCreateImage(dev,&ci,NULL,&im->handle));
 VkMemoryRequirements req;vkGetImageMemoryRequirements(dev,im->handle,&req);
 if(!allocate(req,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,&im->mem))return 0;
 CHECK(vkBindImageMemory(dev,im->handle,im->mem,0));
 im->w=w;im->h=h;return 1;
}
static void transition(VkImage im,VkImageLayout old,VkImageLayout next,VkAccessFlags src,VkAccessFlags dst){
 VkImageMemoryBarrier bar={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.image=im,.oldLayout=old,.newLayout=next,
 .srcAccessMask=src,.dstAccessMask=dst,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
 .subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
 vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,NULL,0,NULL,1,&bar);
}
static int multipass(unsigned w,unsigned h,unsigned ow,unsigned oh){
 Image *a=images,*b=images+1;
 int changed=a->w!=w||a->h!=h||b->w!=ow||b->h!=oh;
 if(changed){
  release_images();
  if(!make_image(a,w,h)||!make_image(b,ow,oh))return 0;
 }
 VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={w,h,1}};
 transition(a->handle,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,VK_ACCESS_TRANSFER_WRITE_BIT);
 vkCmdCopyBufferToImage(cmd,buffers[0].buf,a->handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
 transition(a->handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
 transition(b->handle,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,0,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
 struct libra_image_vk_t input={.handle=a->handle,.format=COLOR,.width=w,.height=h},output={.handle=b->handle,.format=COLOR,.width=ow,.height=oh};
 struct libra_viewport_t viewport={.width=ow,.height=oh};
 struct frame_vk_opt_t opts={.version=5,.clear_history=changed,.frame_direction=1,.total_subframes=1,.current_subframe=1,.aspect_ratio=(float)ow/oh,.frames_per_second=59.18f,.frametime_delta=17};
 if(!libra_ok(libra_vk_filter_chain_frame(&chain,cmd,frames++,input,output,&viewport,NULL,&opts)))return 0;
 transition(b->handle,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
 return 1;
}
static int dispatch(unsigned w,unsigned h,unsigned ow,unsigned oh,unsigned strength){
 CHECK(vkResetCommandBuffer(cmd,0));
 VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
 CHECK(vkBeginCommandBuffer(cmd,&begin));
 if(chain){
  if(!multipass(w,h,ow,oh))return 0;
 }else{
  Image *out=images+1;
  if(out->w!=ow||out->h!=oh){
   release_images();
   if(!make_image(out,ow,oh))return 0;
  }
  if(!ensure_output((VkDeviceSize)ow*oh*4))return 0;
  uint32_t pc[]={ow,oh,w,w,h,0,0,ow,oh,active,strength,0,h/224,0};
  vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);
  vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pl,0,1,&set,0,NULL);
  vkCmdPushConstants(cmd,pl,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof pc,pc);
  vkCmdDispatch(cmd,(ow+7)/8,(oh+7)/8,1);
  VkMemoryBarrier bar={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT};
  vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,1,&bar,0,NULL,0,NULL);
  transition(out->handle,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,VK_ACCESS_TRANSFER_WRITE_BIT);
  VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={ow,oh,1}};
  vkCmdCopyBufferToImage(cmd,buffers[1].buf,out->handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
  transition(out->handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
 }
 CHECK(vkEndCommandBuffer(cmd));
 VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
 CHECK(vkResetFences(dev,1,&fence));
 CHECK(vkQueueSubmit(queue,1,&submit,fence));
 CHECK(vkWaitForFences(dev,1,&fence,VK_TRUE,UINT64_MAX));
 return 1;
}
SDL_Texture *crt_texture(SDL_Renderer *renderer,unsigned id,unsigned strength,const void *src,int w,int h,int pitch,SDL_PixelFormat fmt,int ow,int oh){
 static int failed;
 if(failed||id<1||id>16||strength>100||w<1||h<1||ow<1||oh<1||w>1920||h>1080)return NULL;
 if(!dev&&!init(renderer)){failed=1;return NULL;}
 if(!select_filter(id))return NULL;
 if(!SDL_ConvertPixels(w,h,fmt,src,pitch,SDL_PIXELFORMAT_ARGB8888,buffers[0].ptr,w*4))return NULL;
 /* Geom uses feedback from the previous pass. Prime new history before display. */
 int prime=id==12&&(images[0].w!=(unsigned)w||images[0].h!=(unsigned)h||
                    images[1].w!=(unsigned)ow||images[1].h!=(unsigned)oh);
 if((prime&&!dispatch(w,h,ow,oh,strength))||!dispatch(w,h,ow,oh,strength)){failed=1;return NULL;}
 /* As on Windows, multipass presets own their full output. No extra
    interpolation with the unfiltered raster, even when strength was saved. */
 if(!view){
  SDL_PropertiesID props=SDL_CreateProperties();
  SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER,SDL_PIXELFORMAT_BGRA32);
  SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER,ow);
  SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER,oh);
  SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_VULKAN_TEXTURE_NUMBER,(Sint64)(uintptr_t)images[1].handle);
  SDL_SetNumberProperty(props,SDL_PROP_TEXTURE_CREATE_VULKAN_LAYOUT_NUMBER,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  view=SDL_CreateTextureWithProperties(renderer,props);
  SDL_DestroyProperties(props);
  if(!view){fprintf(stderr,"CRT texture: %s\n",SDL_GetError());return NULL;}
  SDL_SetTextureBlendMode(view,SDL_BLENDMODE_NONE);
 }
 return view;
}
