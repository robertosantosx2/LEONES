#include <vulkan/vulkan.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <numeric>
#include <string>
#include <vector>

namespace {
[[noreturn]] void fail(const std::string& s) { std::cerr << "FAIL: " << s << '\n'; std::exit(1); }
void ck(VkResult r, const char* op) { if (r != VK_SUCCESS) fail(std::string(op) + " VkResult=" + std::to_string(r)); }
std::vector<uint32_t> spirv(const char* p) {
  std::ifstream f(p, std::ios::binary | std::ios::ate); if (!f) fail("cannot open SPIR-V");
  auto n=f.tellg(); if(n<=0 || (static_cast<uint64_t>(n)%4)) fail("bad SPIR-V size");
  std::vector<uint32_t> v(static_cast<size_t>(n)/4); f.seekg(0);
  if(!f.read(reinterpret_cast<char*>(v.data()),n) || v[0]!=0x07230203u) fail("bad SPIR-V contents"); return v;
}
uint32_t memtype(VkPhysicalDevice p,uint32_t bits) {
  VkPhysicalDeviceMemoryProperties m{}; vkGetPhysicalDeviceMemoryProperties(p,&m);
  for(uint32_t i=0;i<m.memoryTypeCount;i++) if((bits&(1u<<i)) &&
    (m.memoryTypes[i].propertyFlags&(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT))==
    (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) return i;
  fail("no host-visible coherent memory type");
}
double percentile(std::vector<double> v,double q) {
  std::sort(v.begin(),v.end()); return v[static_cast<size_t>(q*(v.size()-1))];
}
}
int main(int argc,char**argv) {
  if(argc!=2){std::cerr<<"usage: a30s-vulkan-compute-bench shader.spv\n";return 2;}
  auto code=spirv(argv[1]);
  VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO}; ai.pApplicationName="LEONES A30s Vulkan microbench"; ai.apiVersion=VK_API_VERSION_1_1;
  VkInstanceCreateInfo ii{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; ii.pApplicationInfo=&ai; VkInstance inst{}; ck(vkCreateInstance(&ii,nullptr,&inst),"vkCreateInstance");
  uint32_t np=0; ck(vkEnumeratePhysicalDevices(inst,&np,nullptr),"enumerate"); if(!np)fail("no physical device");
  std::vector<VkPhysicalDevice> ps(np); ck(vkEnumeratePhysicalDevices(inst,&np,ps.data()),"enumerate devices");
  VkPhysicalDevice phys{}; VkPhysicalDeviceProperties props{};
  for(auto p:ps){VkPhysicalDeviceProperties x{};vkGetPhysicalDeviceProperties(p,&x);if(std::string(x.deviceName).find("Mali-G71")!=std::string::npos){phys=p;props=x;break;}}
  if(!phys)fail("Mali-G71 not found");
  uint32_t nf=0;vkGetPhysicalDeviceQueueFamilyProperties(phys,&nf,nullptr);std::vector<VkQueueFamilyProperties> fs(nf);vkGetPhysicalDeviceQueueFamilyProperties(phys,&nf,fs.data());
  uint32_t family=UINT32_MAX;for(uint32_t i=0;i<nf;i++)if(fs[i].queueCount&&(fs[i].queueFlags&VK_QUEUE_COMPUTE_BIT)){family=i;break;}if(family==UINT32_MAX)fail("no compute queue");
  float priority=1;VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};qi.queueFamilyIndex=family;qi.queueCount=1;qi.pQueuePriorities=&priority;
  VkDeviceCreateInfo di{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};di.queueCreateInfoCount=1;di.pQueueCreateInfos=&qi;VkDevice dev{};ck(vkCreateDevice(phys,&di,nullptr,&dev),"vkCreateDevice");
  VkQueue queue{};vkGetDeviceQueue(dev,family,0,&queue);
  VkDescriptorSetLayoutBinding bind{};bind.binding=0;bind.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;bind.descriptorCount=1;bind.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT;
  VkDescriptorSetLayoutCreateInfo sli{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};sli.bindingCount=1;sli.pBindings=&bind;VkDescriptorSetLayout sl{};ck(vkCreateDescriptorSetLayout(dev,&sli,nullptr,&sl),"set layout");
  VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(uint32_t)};VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};pli.setLayoutCount=1;pli.pSetLayouts=&sl;pli.pushConstantRangeCount=1;pli.pPushConstantRanges=&range;VkPipelineLayout pl{};ck(vkCreatePipelineLayout(dev,&pli,nullptr,&pl),"pipeline layout");
  VkShaderModuleCreateInfo smi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};smi.codeSize=code.size()*4;smi.pCode=code.data();VkShaderModule sm{};ck(vkCreateShaderModule(dev,&smi,nullptr,&sm),"shader");
  VkPipelineShaderStageCreateInfo stage{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;stage.module=sm;stage.pName="main";
  VkComputePipelineCreateInfo pci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};pci.stage=stage;pci.layout=pl;VkPipeline pipe{};ck(vkCreateComputePipelines(dev,VK_NULL_HANDLE,1,&pci,nullptr,&pipe),"pipeline");
  VkDescriptorPoolSize psize{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1};VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};dpi.maxSets=1;dpi.poolSizeCount=1;dpi.pPoolSizes=&psize;VkDescriptorPool dp{};ck(vkCreateDescriptorPool(dev,&dpi,nullptr,&dp),"descriptor pool");
  VkDescriptorSetAllocateInfo sai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};sai.descriptorPool=dp;sai.descriptorSetCount=1;sai.pSetLayouts=&sl;VkDescriptorSet ds{};ck(vkAllocateDescriptorSets(dev,&sai,&ds),"descriptor set");
  VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};cpi.queueFamilyIndex=family;cpi.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;VkCommandPool cp{};ck(vkCreateCommandPool(dev,&cpi,nullptr,&cp),"command pool");
  VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};cai.commandPool=cp;cai.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;cai.commandBufferCount=1;VkCommandBuffer cmd{};ck(vkAllocateCommandBuffers(dev,&cai,&cmd),"command buffer");
  VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};VkFence fence{};ck(vkCreateFence(dev,&fci,nullptr,&fence),"fence");
  const uint32_t sizes[]={1024,16384,262144,1048576};
  std::cout<<"device="<<props.deviceName<<" api="<<VK_VERSION_MAJOR(props.apiVersion)<<"."<<VK_VERSION_MINOR(props.apiVersion)<<"."<<VK_VERSION_PATCH(props.apiVersion)<<"\n";
  std::cout<<"elements,bytes,iterations,median_ms,p95_ms,effective_MB_s,checksum\n";
  for(uint32_t count:sizes) {
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};bi.size=static_cast<VkDeviceSize>(count)*4;bi.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;bi.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
    VkBuffer buf{};ck(vkCreateBuffer(dev,&bi,nullptr,&buf),"buffer");VkMemoryRequirements mr{};vkGetBufferMemoryRequirements(dev,buf,&mr);
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};mai.allocationSize=mr.size;mai.memoryTypeIndex=memtype(phys,mr.memoryTypeBits);VkDeviceMemory mem{};ck(vkAllocateMemory(dev,&mai,nullptr,&mem),"memory");ck(vkBindBufferMemory(dev,buf,mem,0),"bind");
    uint32_t* data=nullptr;ck(vkMapMemory(dev,mem,0,bi.size,0,reinterpret_cast<void**>(&data)),"map");
    uint64_t expected=0;for(uint32_t i=0;i<count;i++){data[i]=i;expected+=static_cast<uint64_t>(i)*3+7;}
    VkDescriptorBufferInfo dbi{buf,0,bi.size};VkWriteDescriptorSet wr{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};wr.dstSet=ds;wr.dstBinding=0;wr.descriptorCount=1;wr.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;wr.pBufferInfo=&dbi;vkUpdateDescriptorSets(dev,1,&wr,0,nullptr);
    auto dispatch=[&](){
      ck(vkResetFences(dev,1,&fence),"reset fence");ck(vkResetCommandBuffer(cmd,0),"reset command");
      VkCommandBufferBeginInfo cb{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};cb.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;ck(vkBeginCommandBuffer(cmd,&cb),"begin");
      vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipe);vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pl,0,1,&ds,0,nullptr);vkCmdPushConstants(cmd,pl,VK_SHADER_STAGE_COMPUTE_BIT,0,4,&count);vkCmdDispatch(cmd,(count+63)/64,1,1);ck(vkEndCommandBuffer(cmd),"end");
      VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};si.commandBufferCount=1;si.pCommandBuffers=&cmd;ck(vkQueueSubmit(queue,1,&si,fence),"submit");ck(vkWaitForFences(dev,1,&fence,VK_TRUE,30000000000ull),"wait");
    };
    dispatch(); // warm-up
    std::vector<double> times;times.reserve(31);
    for(int it=0;it<31;it++){for(uint32_t i=0;i<count;i++)data[i]=i;auto t0=std::chrono::steady_clock::now();dispatch();auto t1=std::chrono::steady_clock::now();times.push_back(std::chrono::duration<double,std::milli>(t1-t0).count());}
    uint64_t sum=0;for(uint32_t i=0;i<count;i++){uint32_t want=i*3u+7u;if(data[i]!=want)fail("output mismatch at "+std::to_string(i));sum+=data[i];}
    if(sum!=expected)fail("checksum mismatch");
    double med=percentile(times,0.50),p95=percentile(times,0.95);double mbps=(static_cast<double>(count)*8.0)/(med/1000.0)/1e6;
    std::cout<<count<<","<<bi.size<<",31,"<<med<<","<<p95<<","<<mbps<<","<<sum<<"\n";
    vkUnmapMemory(dev,mem);vkDestroyBuffer(dev,buf,nullptr);vkFreeMemory(dev,mem,nullptr);
  }
  std::cout<<"A30S_VULKAN_COMPUTE_BENCH: PASS\n";
  vkDestroyFence(dev,fence,nullptr);vkDestroyCommandPool(dev,cp,nullptr);vkDestroyDescriptorPool(dev,dp,nullptr);vkDestroyPipeline(dev,pipe,nullptr);vkDestroyShaderModule(dev,sm,nullptr);vkDestroyPipelineLayout(dev,pl,nullptr);vkDestroyDescriptorSetLayout(dev,sl,nullptr);vkDestroyDevice(dev,nullptr);vkDestroyInstance(inst,nullptr);return 0;
}
