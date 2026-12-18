#include <switch.h>
#include <vulkan/vulkan.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "fog_compute_spv.h"
#include "probe_result.h"

extern VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(VkInstance,const char *);
#define WORDS 1024u
static bool log_checkpoint(FILE *log){return fflush(log)==0&&!ferror(log);}
static bool unsafe_gpu_completion=false;
#define PATTERN UINT32_C(0x464f474e)
#define I(name) PFN_vk##name name=(PFN_vk##name)vk_icdGetInstanceProcAddr(instance,"vk" #name); if(!name){fprintf(log,"missing=vk%s\n",#name);goto cleanup;}
#define D(name) PFN_vk##name name=(PFN_vk##name)GetDeviceProcAddr(device,"vk" #name); if(!name){fprintf(log,"missing=vk%s\n",#name);goto cleanup;}
#define CHECK(expr) do{VkResult result_=(expr);fprintf(log,"%s=%d\n",#expr,(int)result_);if(!log_checkpoint(log)||result_!=VK_SUCCESS)goto cleanup;}while(0)
static bool test(FILE *log,bool compute){
 if(fprintf(log,"stage=%s\n",compute?"compute":"transfer")<0||!log_checkpoint(log))return false;
 VkInstance instance=VK_NULL_HANDLE; VkDevice device=VK_NULL_HANDLE;
 VkBuffer buffer=VK_NULL_HANDLE,local=VK_NULL_HANDLE;VkDeviceMemory memory=VK_NULL_HANDLE,local_memory=VK_NULL_HANDLE;
 VkCommandPool pool=VK_NULL_HANDLE;VkFence fence=VK_NULL_HANDLE;
 VkShaderModule shader=VK_NULL_HANDLE;VkDescriptorSetLayout layout=VK_NULL_HANDLE;
 VkPipelineLayout pipeline_layout=VK_NULL_HANDLE;VkPipeline pipeline=VK_NULL_HANDLE;
 VkDescriptorPool descriptors=VK_NULL_HANDLE;
 PFN_vkDestroyShaderModule destroy_shader=NULL;
 PFN_vkDestroyDescriptorSetLayout destroy_layout=NULL;
 PFN_vkDestroyPipelineLayout destroy_pipeline_layout=NULL;
 PFN_vkDestroyPipeline destroy_pipeline=NULL;
 PFN_vkDestroyDescriptorPool destroy_descriptors=NULL;
 void *mapped=NULL;VkPhysicalDevice *physical=NULL;VkQueueFamilyProperties *families=NULL;
 bool ok=false,submitted=false,completed=false;
 PFN_vkDestroyInstance destroy_instance=NULL;PFN_vkDestroyDevice destroy_device=NULL;
 PFN_vkDestroyBuffer destroy_buffer=NULL;PFN_vkFreeMemory free_memory=NULL;
 PFN_vkDestroyCommandPool destroy_pool=NULL;PFN_vkDestroyFence destroy_fence=NULL;
 PFN_vkUnmapMemory unmap=NULL;
 /* NVK explicitly requires opt-in to its experimental driver. Never proceed
  * if the process environment cannot record that opt-in. */
 if(setenv("NVK_I_WANT_A_BROKEN_VULKAN_DRIVER","1",1)!=0){
  fprintf(log,"driver_opt_in_environment_failed\n");
  (void)log_checkpoint(log);
  goto cleanup;
 }
 I(CreateInstance)
 VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="FogNX NVK probe",.apiVersion=VK_API_VERSION_1_1};
 VkInstanceCreateInfo ci={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};
 CHECK(CreateInstance(&ci,NULL,&instance));
 destroy_instance=(PFN_vkDestroyInstance)vk_icdGetInstanceProcAddr(instance,"vkDestroyInstance");
 I(EnumeratePhysicalDevices) I(GetPhysicalDeviceProperties) I(GetPhysicalDeviceQueueFamilyProperties)
 I(GetPhysicalDeviceMemoryProperties) I(CreateDevice) I(GetDeviceProcAddr)
 uint32_t count=0;CHECK(EnumeratePhysicalDevices(instance,&count,NULL));
 if(!count||count>32){fprintf(log,"invalid_device_count=%u\n",count);goto cleanup;}
 physical=calloc(count,sizeof(*physical));if(!physical)goto cleanup;
 CHECK(EnumeratePhysicalDevices(instance,&count,physical));
 VkPhysicalDevice gpu=VK_NULL_HANDLE;uint32_t family=0;VkPhysicalDeviceProperties props,selected_props={0};
 for(uint32_t i=0;i<count&&!gpu;i++){
  GetPhysicalDeviceProperties(physical[i],&props);
  fprintf(log,"candidate=%s vendor=0x%x type=%u api=%u\n",props.deviceName,props.vendorID,(unsigned)props.deviceType,props.apiVersion);
  if(props.vendorID!=0x10de||(props.deviceType!=VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU&&props.deviceType!=VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU))continue;
  uint32_t n=0;GetPhysicalDeviceQueueFamilyProperties(physical[i],&n,NULL);
  if(!n||n>128)continue;
  families=calloc(n,sizeof(*families));if(!families)goto cleanup;
  GetPhysicalDeviceQueueFamilyProperties(physical[i],&n,families);
  for(uint32_t j=0;j<n;j++)if(families[j].queueCount&&(families[j].queueFlags&(compute?VK_QUEUE_COMPUTE_BIT:(VK_QUEUE_GRAPHICS_BIT|VK_QUEUE_COMPUTE_BIT|VK_QUEUE_TRANSFER_BIT)))){gpu=physical[i];family=j;selected_props=props;break;}
  free(families);families=NULL;
 }
 if(!gpu){fprintf(log,"no_nvidia_hardware_compatible_queue\n");goto cleanup;}
 fprintf(log,"selected=%s vendor=0x%x type=%u driver=%u api=%u queue=%u\n",selected_props.deviceName,selected_props.vendorID,(unsigned)selected_props.deviceType,selected_props.driverVersion,selected_props.apiVersion,family);
 float priority=1.f;VkDeviceQueueCreateInfo qi={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
 VkDeviceCreateInfo di={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.queueCreateInfoCount=1,.pQueueCreateInfos=&qi};
 CHECK(CreateDevice(gpu,&di,NULL,&device));
 destroy_device=(PFN_vkDestroyDevice)GetDeviceProcAddr(device,"vkDestroyDevice");
 destroy_buffer=(PFN_vkDestroyBuffer)GetDeviceProcAddr(device,"vkDestroyBuffer");
 free_memory=(PFN_vkFreeMemory)GetDeviceProcAddr(device,"vkFreeMemory");
 destroy_pool=(PFN_vkDestroyCommandPool)GetDeviceProcAddr(device,"vkDestroyCommandPool");
 destroy_fence=(PFN_vkDestroyFence)GetDeviceProcAddr(device,"vkDestroyFence");
 unmap=(PFN_vkUnmapMemory)GetDeviceProcAddr(device,"vkUnmapMemory");
 if(!destroy_device||!destroy_buffer||!free_memory||!destroy_pool||!destroy_fence||!unmap){fprintf(log,"cleanup_functions_missing\n");goto cleanup;}
 D(GetDeviceQueue) D(CreateBuffer) D(GetBufferMemoryRequirements) D(AllocateMemory) D(BindBufferMemory)
 D(MapMemory) D(FlushMappedMemoryRanges) D(InvalidateMappedMemoryRanges) D(CreateCommandPool)
 D(AllocateCommandBuffers) D(BeginCommandBuffer) D(CmdFillBuffer) D(CmdPipelineBarrier) D(CmdCopyBuffer)
 D(EndCommandBuffer) D(CreateFence) D(QueueSubmit) D(WaitForFences)
 VkQueue queue;GetDeviceQueue(device,family,0,&queue);
 VkBufferCreateInfo bi={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=WORDS*sizeof(uint32_t),.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT,.sharingMode=VK_SHARING_MODE_EXCLUSIVE};
 CHECK(CreateBuffer(device,&bi,NULL,&buffer));
 VkMemoryRequirements req;GetBufferMemoryRequirements(device,buffer,&req);
 VkPhysicalDeviceMemoryProperties mp;GetPhysicalDeviceMemoryProperties(gpu,&mp);
 uint32_t mt=UINT32_MAX;bool coherent=false;
 for(uint32_t i=0;i<mp.memoryTypeCount;i++){
  VkMemoryPropertyFlags f=mp.memoryTypes[i].propertyFlags;
  if(!(req.memoryTypeBits&(1u<<i))||!(f&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT))continue;
  if(mt==UINT32_MAX||((f&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)&&!coherent)){mt=i;coherent=!!(f&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);}
 }
 if(mt==UINT32_MAX){fprintf(log,"no_host_visible_buffer_memory\n");goto cleanup;}
 VkMemoryAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=mt};
 CHECK(AllocateMemory(device,&ai,NULL,&memory));CHECK(BindBufferMemory(device,buffer,memory,0));
 if(compute){
  bi.usage=VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT|VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
  CHECK(CreateBuffer(device,&bi,NULL,&local));
  VkMemoryRequirements lr;GetBufferMemoryRequirements(device,local,&lr);
  uint32_t lm=UINT32_MAX;
  for(uint32_t i=0;i<mp.memoryTypeCount;i++){
   VkMemoryPropertyFlags f=mp.memoryTypes[i].propertyFlags;
   if(!(lr.memoryTypeBits&(1u<<i))||!(f&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))continue;
   if(lm==UINT32_MAX||!(f&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT))lm=i;
   if(!(f&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT))break;
  }
  if(lm==UINT32_MAX){fprintf(log,"no_device_local_buffer_memory\n");goto cleanup;}
  VkMemoryAllocateInfo la={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=lr.size,.memoryTypeIndex=lm};
  CHECK(AllocateMemory(device,&la,NULL,&local_memory));
  CHECK(BindBufferMemory(device,local,local_memory,0));
  fprintf(log,"device_local_type=%u flags=0x%x\n",lm,(unsigned)mp.memoryTypes[lm].propertyFlags);
 }
 CHECK(MapMemory(device,memory,0,VK_WHOLE_SIZE,0,&mapped));
 for(unsigned i=0;i<WORDS;i++)((uint32_t*)mapped)[i]=compute?(i ^ UINT32_C(0x13579bdf)):0;
 VkMappedMemoryRange mr={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,.memory=memory,.offset=0,.size=VK_WHOLE_SIZE};
 if(!coherent)CHECK(FlushMappedMemoryRanges(device,1,&mr));
 VkCommandPoolCreateInfo pi={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.queueFamilyIndex=family};
 CHECK(CreateCommandPool(device,&pi,NULL,&pool));
 VkCommandBufferAllocateInfo ca={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
 VkCommandBuffer cmd;CHECK(AllocateCommandBuffers(device,&ca,&cmd));
 VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
 CHECK(BeginCommandBuffer(cmd,&begin));
 if(compute){
  VkBufferMemoryBarrier input_barrier={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=buffer,.offset=0,.size=VK_WHOLE_SIZE};
  CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,1,&input_barrier,0,NULL);
  VkBufferCopy copy={.size=WORDS*sizeof(uint32_t)};
  CmdCopyBuffer(cmd,buffer,local,1,&copy);
  VkBufferMemoryBarrier upload=input_barrier;
  upload.buffer=local;upload.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
  upload.dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT;
  CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,0,NULL,1,&upload,0,NULL);
  destroy_shader=(PFN_vkDestroyShaderModule)GetDeviceProcAddr(device,"vkDestroyShaderModule");
  destroy_layout=(PFN_vkDestroyDescriptorSetLayout)GetDeviceProcAddr(device,"vkDestroyDescriptorSetLayout");
  destroy_pipeline_layout=(PFN_vkDestroyPipelineLayout)GetDeviceProcAddr(device,"vkDestroyPipelineLayout");
  destroy_pipeline=(PFN_vkDestroyPipeline)GetDeviceProcAddr(device,"vkDestroyPipeline");
  destroy_descriptors=(PFN_vkDestroyDescriptorPool)GetDeviceProcAddr(device,"vkDestroyDescriptorPool");
  if(!destroy_shader||!destroy_layout||!destroy_pipeline_layout||!destroy_pipeline||!destroy_descriptors){fprintf(log,"compute_cleanup_functions_missing\n");goto cleanup;}
  D(CreateShaderModule) D(CreateDescriptorSetLayout) D(CreatePipelineLayout) D(CreateComputePipelines)
  D(CreateDescriptorPool) D(AllocateDescriptorSets) D(UpdateDescriptorSets)
  D(CmdBindPipeline) D(CmdBindDescriptorSets) D(CmdDispatch)
  VkShaderModuleCreateInfo sm={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=sizeof(fog_compute_spv),.pCode=fog_compute_spv};
  CHECK(CreateShaderModule(device,&sm,NULL,&shader));
  VkDescriptorSetLayoutBinding binding={.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT};
  VkDescriptorSetLayoutCreateInfo li={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=1,.pBindings=&binding};
  CHECK(CreateDescriptorSetLayout(device,&li,NULL,&layout));
  VkPipelineLayoutCreateInfo pli={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&layout};
  CHECK(CreatePipelineLayout(device,&pli,NULL,&pipeline_layout));
  VkComputePipelineCreateInfo pci={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,.stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=shader,.pName="main"},.layout=pipeline_layout};
  CHECK(CreateComputePipelines(device,VK_NULL_HANDLE,1,&pci,NULL,&pipeline));
  VkDescriptorPoolSize ps={.type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.descriptorCount=1};
  VkDescriptorPoolCreateInfo dpi={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=1,.pPoolSizes=&ps};
  CHECK(CreateDescriptorPool(device,&dpi,NULL,&descriptors));
  VkDescriptorSetAllocateInfo dsa={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=descriptors,.descriptorSetCount=1,.pSetLayouts=&layout};
  VkDescriptorSet set;CHECK(AllocateDescriptorSets(device,&dsa,&set));
  VkDescriptorBufferInfo db={.buffer=local,.offset=0,.range=WORDS*sizeof(uint32_t)};
  VkWriteDescriptorSet write={.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=set,.dstBinding=0,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&db};
  UpdateDescriptorSets(device,1,&write,0,NULL);
  CmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);
  CmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline_layout,0,1,&set,0,NULL);
  CmdDispatch(cmd,WORDS/64,1,1);
  VkBufferMemoryBarrier download=upload;
  download.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT;download.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
  VkBufferMemoryBarrier reuse=input_barrier;
  reuse.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;reuse.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
  CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,1,&download,0,NULL);
  CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,1,&reuse,0,NULL);
  CmdCopyBuffer(cmd,local,buffer,1,&copy);
 }else{
  /* Order the initial CPU writes before the GPU overwrites the same range. */
  VkBufferMemoryBarrier overwrite={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=buffer,.offset=0,.size=VK_WHOLE_SIZE};
  CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,1,&overwrite,0,NULL);
  CmdFillBuffer(cmd,buffer,0,WORDS*sizeof(uint32_t),PATTERN);
 }
 VkBufferMemoryBarrier barrier={.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.buffer=buffer,.offset=0,.size=VK_WHOLE_SIZE};
 CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,NULL,1,&barrier,0,NULL);
 CHECK(EndCommandBuffer(cmd));
 VkFenceCreateInfo fi={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};CHECK(CreateFence(device,&fi,NULL,&fence));
 VkSubmitInfo si={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
 /* Treat a failed submission conservatively: completion is not proven. */
 submitted=true;CHECK(QueueSubmit(queue,1,&si,fence));
 VkResult waited=WaitForFences(device,1,&fence,VK_TRUE,UINT64_C(5000000000));
 if(fprintf(log,"fence_result=%d\n",(int)waited)<0||!log_checkpoint(log))goto cleanup;
 if(waited!=VK_SUCCESS)goto cleanup;
 completed=true;
 if(!coherent)CHECK(InvalidateMappedMemoryRanges(device,1,&mr));
 for(unsigned i=0;i<WORDS;i++){uint32_t expected=compute?((i ^ UINT32_C(0x13579bdf))*3u+7u):PATTERN;if(((const uint32_t*)mapped)[i]!=expected){fprintf(log,"mismatch=%u got=0x%08x expected=0x%08x\n",i,((const uint32_t*)mapped)[i],expected);goto cleanup;}}
 fprintf(log,"verified_words=%u coherent=%d\n",WORDS,coherent);ok=true;
cleanup:
 free(families);free(physical);
 /* Never wait indefinitely or destroy resources with unknown GPU ownership.
  * This one-shot probe intentionally retains them until process termination. */
 if(submitted&&!completed){
  unsafe_gpu_completion=true;
  (void)fprintf(log,"gpu_completion_unconfirmed_resources_retained\\n");(void)log_checkpoint(log);
  printf("GPU completion unknown. Exiting now to release retained resources. Reboot if the driver stalls.\\n");
  return false;
 }
 if(mapped&&unmap)unmap(device,memory);
 if(fence&&destroy_fence)destroy_fence(device,fence,NULL);
 if(pool&&destroy_pool)destroy_pool(device,pool,NULL);
 if(descriptors&&destroy_descriptors)destroy_descriptors(device,descriptors,NULL);
 if(pipeline&&destroy_pipeline)destroy_pipeline(device,pipeline,NULL);
 if(pipeline_layout&&destroy_pipeline_layout)destroy_pipeline_layout(device,pipeline_layout,NULL);
 if(layout&&destroy_layout)destroy_layout(device,layout,NULL);
 if(shader&&destroy_shader)destroy_shader(device,shader,NULL);
 if(local&&destroy_buffer)destroy_buffer(device,local,NULL);
 if(local_memory&&free_memory)free_memory(device,local_memory,NULL);
 if(buffer&&destroy_buffer)destroy_buffer(device,buffer,NULL);
 if(memory&&free_memory)free_memory(device,memory,NULL);
 if(device&&destroy_device)destroy_device(device,NULL);
 if(instance&&destroy_instance)destroy_instance(instance,NULL);
 return ok;
}
int main(void){
 int probe_exit_code=1;
 mkdir("sdmc:/switch/FogNX",0777);consoleInit(NULL);
 FILE *log=fopen("sdmc:/switch/FogNX/nvk-execution.txt","w");
 if(!log){
  printf("Cannot open SD log. GPU test disabled; no GPU work attempted.\n");
  printf("Check SD access, then relaunch. Press PLUS to exit.\n");
  PadState unavailable;padConfigureInput(1,HidNpadStyleSet_NpadStandard);padInitializeDefault(&unavailable);
  while(appletMainLoop()){
   padUpdate(&unavailable);
   if(padGetButtonsDown(&unavailable)&HidNpadButton_Plus)break;
   consoleUpdate(NULL);
  }
  consoleExit(NULL);return 1;
 }
 if(log){
 if(setvbuf(log,NULL,_IONBF,0)!=0){printf("Cannot configure SD log. GPU test disabled.\n");fclose(log);consoleExit(NULL);return 1;}
 printf("FogNX 0.6.0: native Vulkan transfer and compute test\n");
 printf("Experimental driver: release A, then press A to run; PLUS to cancel.\n");
 consoleUpdate(NULL);
 PadState confirm;padConfigureInput(1,HidNpadStyleSet_NpadStandard);padInitializeDefault(&confirm);
 bool consent=false, armed=false;
 while(appletMainLoop()){
  padUpdate(&confirm);u64 down=padGetButtonsDown(&confirm);
  if(down&HidNpadButton_Plus)break;
  if(armed&&(down&HidNpadButton_A)){consent=true;break;}
  if(!(padGetButtons(&confirm)&HidNpadButton_A))armed=true;
  consoleUpdate(NULL);
 }
 if(!consent){fprintf(log,"RESULT=CANCELLED\n");fclose(log);consoleExit(NULL);return 0;}
 consoleUpdate(NULL);if(fprintf(log,"probe=nvk_execution_v4\n")<0||!log_checkpoint(log)){fclose(log);consoleExit(NULL);return 1;}
 bool transfer=test(log,false);
 bool transfer_logged=fprintf(log,"TRANSFER=%s\n",transfer?"PASS":"FAIL")>=0&&log_checkpoint(log);
 if(!transfer_logged){printf("SD log write failed; compute stage disabled.\n");fclose(log);consoleExit(NULL);return 1;}
 if(unsafe_gpu_completion){
  (void)fprintf(log,"COMPUTE=SKIPPED\\nRESULT=FAIL\\n");(void)log_checkpoint(log);
  (void)fclose(log);consoleExit(NULL);return 2;
 }
 bool compute=transfer&&test(log,true);
 if(unsafe_gpu_completion){
  (void)fprintf(log,"COMPUTE=FAIL\\nRESULT=FAIL\\n");(void)log_checkpoint(log);
  (void)fclose(log);consoleExit(NULL);return 2;
 }
 bool final_logged=fprintf(log,"COMPUTE=%s\nRESULT=%s\n",transfer?(compute?"PASS":"FAIL"):"SKIPPED",compute?"PASS":"FAIL")>=0&&log_checkpoint(log);
 int close_status=fclose(log);
 if(!final_logged||close_status!=0){
  printf("Final SD log could not be confirmed; GPU result is UNVERIFIED.\n");
  compute=false;
 }else{
  probe_exit_code=fog_nvk_probe_exit_code(consent,final_logged&&close_status==0,compute);
  printf("%s\nSee /switch/FogNX/nvk-execution.txt\n",compute?"GPU transfer and compute passed":"GPU execution test failed");
 }
 }
 printf("Press PLUS to exit.\n");PadState pad;padConfigureInput(1,HidNpadStyleSet_NpadStandard);padInitializeDefault(&pad);
 while(appletMainLoop()){padUpdate(&pad);if(padGetButtonsDown(&pad)&HidNpadButton_Plus)break;consoleUpdate(NULL);}
 consoleExit(NULL);return probe_exit_code;
}
