#include "rotate/pipeline_cache.h"
#include <cassert>
#include <filesystem>
#include <random>
#include <string>

namespace fs = std::filesystem;
using namespace outrun::rotate;
static std::vector<uint8_t> data(96);
static int loads, saves;
static bool reject;

PFN_vkCreatePipelineCache vkCreatePipelineCache = [](VkDevice, const VkPipelineCacheCreateInfo* info,
    const VkAllocationCallbacks*, VkPipelineCache* handle) {
  if (info->initialDataSize) {
    ++loads;
    if (reject) return VK_ERROR_INITIALIZATION_FAILED;
    assert(info->initialDataSize == data.size());
    assert(!std::memcmp(data.data(), info->pInitialData, data.size()));
  }
  *handle = (VkPipelineCache)1;
  return VK_SUCCESS;
};
PFN_vkGetPipelineCacheData vkGetPipelineCacheData = [](VkDevice, VkPipelineCache, size_t* n, void* out) {
  if (!out) *n = data.size();
  else {
    ++saves;
    assert(*n == data.size());
    std::memcpy(out, data.data(), data.size());
  }
  return VK_SUCCESS;
};
PFN_vkDestroyPipelineCache vkDestroyPipelineCache = [](VkDevice, VkPipelineCache, const VkAllocationCallbacks*) {};

int main() {
  const auto here = fs::current_path();
  const auto dir = fs::temp_directory_path() / ("outrun-pipeline." + std::to_string(std::random_device{}()));
  if (!fs::create_directory(dir)) return 1;
  fs::current_path(dir);
  VkPhysicalDeviceProperties gpu{};
  gpu.vendorID = 12;
  gpu.deviceID = 34;
  VkPipelineCacheHeaderVersionOne h{sizeof(h), VK_PIPELINE_CACHE_HEADER_VERSION_ONE, 12, 34, {}};
  std::memcpy(data.data(), &h, sizeof(h));
  PipelineCache c;
  assert(c.open({}, gpu) == 0);
  assert(c.save({}, gpu) == data.size());
  c.close({});
  assert(c.open({}, gpu) == data.size());
  c.close({});
  reject = true;
  assert(c.open({}, gpu) == 0);
  c.close({});
  gpu.pipelineCacheUUID[0]++;
  assert(c.open({}, gpu) == 0);
  assert(!c.save({}, gpu));
  c.close({});
  assert(loads == 2 && saves == 2);
  assert(!PipelineCache::compatible(data.data(), sizeof(h) - 1, gpu));
  assert(!PipelineCache::compatible(data.data(), 64u << 20, gpu));
  fs::remove("rotate-vulkan.bin");
  fs::current_path(here);
  fs::remove(dir);
}
