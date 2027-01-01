// Device check for the stock Android driver. No guest binary or game files.
#include <vulkan/vulkan.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_vulkan.h>
#include <android/log.h>
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
#include "rotate/vulkan_bindings.h"
#include "pattern.h"
#define LOG(...) __android_log_print(ANDROID_LOG_INFO,"RotateCheck",__VA_ARGS__)
#define CHECK(x) do { auto result = (x); if (result != VK_SUCCESS) throw std::runtime_error(std::string(#x) + " returned " + std::to_string(result)); } while (false)

struct Probe {
  SDL_Window* window{};
  VkInstance instance{};
  VkSurfaceKHR surface{};
  VkPhysicalDevice gpu{};
  VkDevice device{};
  VkQueue queue{};
  uint32_t family{};
  VkSwapchainKHR swap{};
  VkExtent2D extent{};
  VkFormat format{};
  VkCommandPool commands{};
  VkCommandBuffer cmd{};
  VkSemaphore ready{}, done{};
  VkRenderPass pass{};
  VkPipelineLayout layout{};
  VkDescriptorSetLayout sets[2]{};
  VkPipeline pipeline{};
  VkShaderModule vs{}, fs{};
  VkSampler sampler{};
  VkBuffer buffer{};
  VkDeviceMemory memory{};
  struct Image { VkImage handle{}; VkDeviceMemory memory{}; VkImageView view{}; };
  Image images[4]{}, depth{};
  std::vector<VkImageView> screens;
  std::vector<VkFramebuffer> targets;
  outrun::rotate::Bindings heap;
  ~Probe() {
    if (device) {
      vkDeviceWaitIdle(device);
      heap.release();
      for (auto v:targets) vkDestroyFramebuffer(device,v,nullptr);
      for (auto v:screens) vkDestroyImageView(device,v,nullptr);
      vkDestroyPipeline(device,pipeline,nullptr);
      vkDestroyShaderModule(device,vs,nullptr);
      vkDestroyShaderModule(device,fs,nullptr);
      vkDestroyRenderPass(device,pass,nullptr);
      vkDestroyPipelineLayout(device,layout,nullptr);
      for (auto v:sets) vkDestroyDescriptorSetLayout(device,v,nullptr);
      vkDestroySampler(device,sampler,nullptr);
      vkDestroyBuffer(device,buffer,nullptr);
      vkFreeMemory(device,memory,nullptr);
      for (auto p:{&images[0],&images[1],&images[2],&images[3],&depth}) {
        vkDestroyImageView(device,p->view,nullptr);
        vkDestroyImage(device,p->handle,nullptr);
        vkFreeMemory(device,p->memory,nullptr);
      }
      vkDestroySemaphore(device,ready,nullptr);
      vkDestroySemaphore(device,done,nullptr);
      vkDestroyCommandPool(device,commands,nullptr);
      vkDestroySwapchainKHR(device,swap,nullptr);
      vkDestroyDevice(device,nullptr);
    }
    if (surface) SDL_Vulkan_DestroySurface(instance,surface,nullptr);
    if (instance) vkDestroyInstance(instance,nullptr);
  }
  VkDeviceMemory allocate(VkMemoryRequirements requirements, VkMemoryPropertyFlags flags) {
    VkPhysicalDeviceMemoryProperties props;
    vkGetPhysicalDeviceMemoryProperties(gpu,&props);
    for (unsigned i=0;i<props.memoryTypeCount;++i) {
      if (!(requirements.memoryTypeBits & (1u<<i)) || (props.memoryTypes[i].propertyFlags & flags)!=flags) continue;
      VkDeviceMemory mem{};
      VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,nullptr,requirements.size,i};
      CHECK(vkAllocateMemory(device,&a,nullptr,&mem));
      return mem;
    }
    throw std::runtime_error("No suitable memory type");
  }
  VkImageView view(VkImage image,VkFormat fmt,VkImageViewType type,VkImageSubresourceRange range) {
    VkImageViewCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    ci.image=image; ci.viewType=type; ci.format=fmt; ci.subresourceRange=range;
    VkImageView v{}; CHECK(vkCreateImageView(device,&ci,nullptr,&v)); return v;
  }
  void init(SDL_Window* w) {
    window=w;
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion=VK_API_VERSION_1_1;
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ci.pApplicationInfo=&app;
    ci.ppEnabledExtensionNames=SDL_Vulkan_GetInstanceExtensions(&ci.enabledExtensionCount);
    CHECK(vkCreateInstance(&ci,nullptr,&instance));
    if(!SDL_Vulkan_CreateSurface(window,instance,nullptr,&surface)) throw std::runtime_error(SDL_GetError());
    uint32_t count=1;
    CHECK(vkEnumeratePhysicalDevices(instance,&count,&gpu));
    if(!count) throw std::runtime_error("Missing Vulkan device");
    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(gpu,&props);
    VkPhysicalDeviceBufferDeviceAddressFeatures addr{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES};
    VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,&addr};
    vkGetPhysicalDeviceFeatures2(gpu,&features);
    LOG("GPU=%s api=%d.%d.%d BDA=%u Int64=%u dynamic=%u sampled=%u UBO alignment=%zu",props.deviceName,
        VK_VERSION_MAJOR(props.apiVersion),VK_VERSION_MINOR(props.apiVersion),VK_VERSION_PATCH(props.apiVersion),
        addr.bufferDeviceAddress,features.features.shaderInt64,features.features.shaderSampledImageArrayDynamicIndexing,
        props.limits.maxPerStageDescriptorSampledImages,size_t(props.limits.minUniformBufferOffsetAlignment));
    vkGetPhysicalDeviceQueueFamilyProperties(gpu,&count,nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(gpu,&count,families.data());
    for (family=0;family<count;++family) {
      VkBool32 present{};
      CHECK(vkGetPhysicalDeviceSurfaceSupportKHR(gpu,family,surface,&present));
      if (present && (families[family].queueFlags & VK_QUEUE_GRAPHICS_BIT)) break;
    }
    if (family==count) throw std::runtime_error("No graphics + present queue");
    float priority=1;
    VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,nullptr,0,family,1,&priority};
    const char* ext=VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    VkPhysicalDeviceFeatures need{};
    need.shaderSampledImageArrayDynamicIndexing=true;
    VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dc.queueCreateInfoCount=1; dc.pQueueCreateInfos=&q; dc.enabledExtensionCount=1;
    dc.ppEnabledExtensionNames=&ext; dc.pEnabledFeatures=&need;
    CHECK(vkCreateDevice(gpu,&dc,nullptr,&device));
    vkGetDeviceQueue(device,family,0,&queue);
    VkSurfaceCapabilitiesKHR caps{};
    CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu,surface,&caps));
    extent=caps.currentExtent;
    CHECK(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu,surface,&count,nullptr));
    std::vector<VkSurfaceFormatKHR> formats(count);
    CHECK(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu,surface,&count,formats.data()));
    auto sf=formats.at(0);
    for(auto f:formats) if(f.format==VK_FORMAT_R8G8B8A8_UNORM || f.format==VK_FORMAT_B8G8R8A8_UNORM){sf=f;break;}
    format=sf.format;
    VkSwapchainCreateInfoKHR sc{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    sc.surface=surface; sc.minImageCount=caps.minImageCount; sc.imageFormat=format;
    sc.imageColorSpace=sf.colorSpace; sc.imageExtent=extent; sc.imageArrayLayers=1;
    sc.imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT; sc.preTransform=VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    sc.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR; sc.presentMode=VK_PRESENT_MODE_FIFO_KHR; sc.clipped=true;
    CHECK(vkCreateSwapchainKHR(device,&sc,nullptr,&swap));
    CHECK(vkGetSwapchainImagesKHR(device,swap,&count,nullptr));
    std::vector<VkImage> back(count);
    CHECK(vkGetSwapchainImagesKHR(device,swap,&count,back.data()));
    for(auto i:back) screens.push_back(view(i,format,VK_IMAGE_VIEW_TYPE_2D,{VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}));
    VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,nullptr,VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,family};
    CHECK(vkCreateCommandPool(device,&pc,nullptr,&commands));
    VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,nullptr,commands,VK_COMMAND_BUFFER_LEVEL_PRIMARY,1};
    CHECK(vkAllocateCommandBuffers(device,&alloc,&cmd));
    VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    CHECK(vkCreateSemaphore(device,&sem,nullptr,&ready));
    CHECK(vkCreateSemaphore(device,&sem,nullptr,&done));
    LOG("surface=%ux%u format=%d buffers=%u",extent.width,extent.height,format,count);
  }
  void image(Image& i, VkImageViewType type, bool z=false) {
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ci.imageType=type==VK_IMAGE_VIEW_TYPE_3D?VK_IMAGE_TYPE_3D:VK_IMAGE_TYPE_2D;
    ci.format=z?VK_FORMAT_D16_UNORM:VK_FORMAT_R8G8B8A8_UNORM;
    ci.extent=z?VkExtent3D{extent.width,extent.height,1}:VkExtent3D{1,1,1};
    ci.mipLevels=1; ci.arrayLayers=type==VK_IMAGE_VIEW_TYPE_CUBE?6:1;
    if(ci.arrayLayers==6) ci.flags=VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    ci.samples=VK_SAMPLE_COUNT_1_BIT;
    ci.usage=z?VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT:VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
    CHECK(vkCreateImage(device,&ci,nullptr,&i.handle));
    VkMemoryRequirements req{}; vkGetImageMemoryRequirements(device,i.handle,&req);
    i.memory=allocate(req,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    CHECK(vkBindImageMemory(device,i.handle,i.memory,0));
    VkImageSubresourceRange range{z?VK_IMAGE_ASPECT_DEPTH_BIT:VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,ci.arrayLayers};
    i.view=view(i.handle,ci.format,type,range);
    if(z) return;
    VkImageMemoryBarrier bar{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    bar.srcQueueFamilyIndex=bar.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
    bar.image=i.handle; bar.subresourceRange=range; bar.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    bar.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&bar);
    VkClearColorValue c{{&i==images?1.0f:0.125f,1,1,1}};
    vkCmdClearColorImage(cmd,i.handle,bar.newLayout,&c,1,&range);
    bar.srcAccessMask=bar.dstAccessMask; bar.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
    bar.oldLayout=bar.newLayout; bar.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,nullptr,0,nullptr,1,&bar);
  }
  void resources() {
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    CHECK(vkBeginCommandBuffer(cmd,&begin));
    image(images[0],VK_IMAGE_VIEW_TYPE_2D); image(images[1],VK_IMAGE_VIEW_TYPE_2D);
    image(images[2],VK_IMAGE_VIEW_TYPE_3D); image(images[3],VK_IMAGE_VIEW_TYPE_CUBE);
    image(depth,VK_IMAGE_VIEW_TYPE_2D,true);
    CHECK(vkEndCommandBuffer(cmd));
    VkSubmitInfo sub{VK_STRUCTURE_TYPE_SUBMIT_INFO}; sub.commandBufferCount=1; sub.pCommandBuffers=&cmd;
    CHECK(vkQueueSubmit(queue,1,&sub,VK_NULL_HANDLE)); CHECK(vkQueueWaitIdle(queue));
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    CHECK(vkCreateSampler(device,&si,nullptr,&sampler));
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bi.size=2048; bi.usage=VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
    CHECK(vkCreateBuffer(device,&bi,nullptr,&buffer));
    VkMemoryRequirements req{}; vkGetBufferMemoryRequirements(device,buffer,&req);
    memory=allocate(req,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT|VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
    CHECK(vkBindBufferMemory(device,buffer,memory,0));
    void* mapped; CHECK(vkMapMemory(device,memory,0,bi.size,0,&mapped));
    const float values[][4]={{0,0,0.3f,1},{0,0,0.8f,1},{1,0.25f,0.13f,1},{1,0.8f,0.88f,1},{1,1,0,0.5f},{0,0,0,1}};
    for (int i=0;i<6;++i) memcpy(static_cast<char*>(mapped)+i*256,values[i],16);
    const unsigned units[]={15,8,7,5}; memcpy(static_cast<char*>(mapped)+1536,units,16);
    vkUnmapMemory(device,memory);
    for(unsigned n=0;n<2;++n){
      VkDescriptorSetLayoutBinding bindings[4]{};
      for(unsigned j=0;j<4;++j) bindings[j]={j,n?VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC:j==3?VK_DESCRIPTOR_TYPE_SAMPLER:VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,n?1u:16u,VK_SHADER_STAGE_ALL,nullptr};
      VkDescriptorSetLayoutCreateInfo ci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
      ci.bindingCount=n?3:4; ci.pBindings=bindings;
      CHECK(vkCreateDescriptorSetLayout(device,&ci,nullptr,sets+n));
    }
    VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    li.setLayoutCount=2; li.pSetLayouts=sets;
    CHECK(vkCreatePipelineLayout(device,&li,nullptr,&layout));
  }
  void setupPipeline() {
    VkAttachmentDescription a[2]{};
    for (unsigned i=0;i<2;++i){
      a[i].format=i?VK_FORMAT_D16_UNORM:format;
      a[i].samples=VK_SAMPLE_COUNT_1_BIT; a[i].loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;
      a[i].storeOp=i?VK_ATTACHMENT_STORE_OP_DONT_CARE:VK_ATTACHMENT_STORE_OP_STORE;
      a[i].stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;a[i].stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
      a[i].finalLayout=i?VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    }
    VkAttachmentReference ref{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}, z{1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{}; sub.colorAttachmentCount=1; sub.pColorAttachments=&ref; sub.pDepthStencilAttachment=&z;
    VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rp.attachmentCount=2; rp.pAttachments=a; rp.subpassCount=1; rp.pSubpasses=&sub;
    CHECK(vkCreateRenderPass(device,&rp,nullptr,&pass));
    for(auto screen:screens){
      VkImageView views[]={screen,depth.view}; VkFramebuffer f{};
      VkFramebufferCreateInfo info{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,nullptr,0,pass,2,views,extent.width,extent.height,1};
      CHECK(vkCreateFramebuffer(device,&info,nullptr,&f));
      targets.push_back(f);
    }
    VkShaderModuleCreateInfo v{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,nullptr,0,sizeof(vert),vert};
    VkShaderModuleCreateInfo f{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,nullptr,0,sizeof(frag),frag};
    CHECK(vkCreateShaderModule(device,&v,nullptr,&vs)); CHECK(vkCreateShaderModule(device,&f,nullptr,&fs));
    VkPipelineShaderStageCreateInfo stages[]={
      {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_VERTEX_BIT,vs,"main"},
      {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_FRAGMENT_BIT,fs,"main"}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkViewport vp{0,0,float(extent.width),float(extent.height),0,1};
    VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,nullptr,0,1,&vp,1};
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.lineWidth=1;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable=ds.depthWriteEnable=true; ds.depthCompareOp=VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState blend{};
    blend.colorWriteMask=15; blend.blendEnable=true; blend.srcColorBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA;
    blend.dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; blend.srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE;
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount=1; cb.pAttachments=&blend;
    VkDynamicState dynamic=VK_DYNAMIC_STATE_SCISSOR;
    VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,nullptr,0,1,&dynamic};
    VkGraphicsPipelineCreateInfo pc{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pc.stageCount=2;pc.pStages=stages;pc.pVertexInputState=&vi;pc.pInputAssemblyState=&ia;
    pc.pViewportState=&viewport;pc.pRasterizationState=&raster;pc.pMultisampleState=&ms;
    pc.pDepthStencilState=&ds;pc.pColorBlendState=&cb;pc.pDynamicState=&dyn;pc.layout=layout;pc.renderPass=pass;
    CHECK(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&pc,nullptr,&pipeline));
  }
  void frame() {
    uint32_t index;
    auto r=vkAcquireNextImageKHR(device,swap,2000000000,ready,VK_NULL_HANDLE,&index);
    if(r!=VK_SUBOPTIMAL_KHR) CHECK(r);
    CHECK(heap.recycle());
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    CHECK(vkBeginCommandBuffer(cmd,&begin));
    VkClearValue clear[2]{}; clear[1].depthStencil.depth=1;
    VkRenderPassBeginInfo info{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,nullptr,pass,targets.at(index),{{0,0},extent},2,clear};
    vkCmdBeginRenderPass(cmd,&info,VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
    outrun::rotate::Material m;
    m.flat.fill(images[0].view);m.volume.fill(images[2].view);
    m.cube.fill(images[3].view);m.sampler.fill(sampler);
    auto draw=[&](unsigned x,unsigned y,unsigned w,unsigned h,unsigned flat,unsigned vertex,unsigned pixel){
      VkRect2D rect{{int(x),int(y)},{w,h}};
      vkCmdSetScissor(cmd,0,1,&rect);
      m.flat[15]=images[flat].view;
      CHECK(heap.bind(device,cmd,layout,sets[0],sets[1],m,{buffer,{vertex*256u,pixel*256u,1536},{16,16,16}}));
      vkCmdDraw(cmd,3,1,0,0);
    };
    unsigned w=extent.width/2,h=extent.height/2;
    draw(0,0,2*w,2*h,0,0,2);
    draw(w,0,w,2*h,1,0,3);
    draw(0,h,2*w,h,0,0,4);
    draw(0,0,2*w,2*h,0,1,5); // farther black triangle must fail the depth test
    vkCmdEndRenderPass(cmd); CHECK(vkEndCommandBuffer(cmd));
    VkPipelineStageFlags stage=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo sub{VK_STRUCTURE_TYPE_SUBMIT_INFO,nullptr,1,&ready,&stage,1,&cmd,1,&done};
    CHECK(vkQueueSubmit(queue,1,&sub,VK_NULL_HANDLE));
    VkPresentInfoKHR p{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,nullptr,1,&done,1,&swap,&index};
    r=vkQueuePresentKHR(queue,&p);
    if (r!=VK_SUBOPTIMAL_KHR) CHECK(r);
    CHECK(vkQueueWaitIdle(queue));
  }
};

// Android lifecycle events are delivered to event watches before the queue
// is flushed. A surface invalidated while paused must be rebuilt on resume.
#include <atomic>
static std::atomic<bool> background{false}, recreate{false};
static bool SDLCALL lifecycle(void*, SDL_Event* e) {
  if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND) {
    background = true;
    recreate = true;
  }
  if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND) background = false;
  return true;
}

int main(int, char**) {
  if (!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD)) {LOG("FAIL %s",SDL_GetError()); return 1;}
  SDL_Window* window=SDL_CreateWindow("Rotate display check",720,720,SDL_WINDOW_VULKAN|SDL_WINDOW_FULLSCREEN);
  if (!window) {LOG("FAIL %s",SDL_GetError());return 2;}
  bool quit=false;
  SDL_AddEventWatch(lifecycle,nullptr);
  int status=0;
  try {
    while(!quit) {
      SDL_Event event;
      if (background) {
        if (SDL_WaitEventTimeout(&event,200) && event.type==SDL_EVENT_QUIT) quit=true;
        continue;
      }
      recreate=false;
      Probe p;
      p.init(window); p.resources(); p.setupPipeline();
      int frames=0;
      while(!quit&&!recreate) {
        while(SDL_PollEvent(&event)) {
          if(event.type==SDL_EVENT_QUIT) quit=true;
          if(event.type==SDL_EVENT_WINDOW_EXPOSED || event.type==SDL_EVENT_DID_ENTER_FOREGROUND) frames=0;
          if(event.type==SDL_EVENT_GAMEPAD_ADDED) LOG("pad=%s",SDL_GetGamepadNameForID(event.gdevice.which));
        }
        if(!quit&&!recreate) {
          if(frames<6) {p.frame(); if(++frames==6) LOG("PRESENTED 6 frames");}
          else SDL_Delay(32);
        }
      }
    }
  } catch(const std::exception& e){LOG("FAIL %s",e.what()); status=3;}
  SDL_RemoveEventWatch(lifecycle,nullptr);
  SDL_DestroyWindow(window);SDL_Quit();return status;
}
