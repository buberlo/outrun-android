#pragma once
#include <volk.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <shared_mutex>
#include <vector>

namespace outrun::rotate {

// Private to this installation. The compiler's cache identifier must match
// the current Vulkan device, even when two phones have the same model name.
class PipelineCache {
  static constexpr auto file = "rotate-vulkan.bin";
  static constexpr auto pending = "rotate-vulkan.tmp";
  static constexpr size_t limit = 32u << 20;
  VkPipelineCache cache = VK_NULL_HANDLE;
  std::shared_mutex mutex;

 public:
  static bool compatible(const uint8_t* data, size_t size, const VkPhysicalDeviceProperties& gpu) {
    VkPipelineCacheHeaderVersionOne h{};
    if (size <= sizeof(h) || size > limit) return false;
    std::memcpy(&h, data, sizeof(h));
    return h.headerSize == sizeof(h) && h.headerVersion == VK_PIPELINE_CACHE_HEADER_VERSION_ONE &&
           h.vendorID == gpu.vendorID && h.deviceID == gpu.deviceID &&
           std::memcmp(h.pipelineCacheUUID, gpu.pipelineCacheUUID, VK_UUID_SIZE) == 0;
  }

  size_t open(VkDevice device, const VkPhysicalDeviceProperties& gpu) {
    std::vector<uint8_t> bytes;
    if (auto* f = std::fopen(file, "rb")) {
      const auto len = std::fseek(f, 0, SEEK_END) == 0 ? std::ftell(f) : -1;
      if (len > 0 && size_t(len) <= limit && std::fseek(f, 0, SEEK_SET) == 0) {
        bytes.resize(size_t(len));
        if (std::fread(bytes.data(), 1, bytes.size(), f) != bytes.size() ||
            !compatible(bytes.data(), bytes.size(), gpu)) bytes.clear();
      }
      std::fclose(f);
    }
    VkPipelineCacheCreateInfo info{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    if (!bytes.empty()) {
      info.initialDataSize = bytes.size();
      info.pInitialData = bytes.data();
      if (vkCreatePipelineCache(device, &info, nullptr, &cache) == VK_SUCCESS) return bytes.size();
      info.initialDataSize = 0;
      info.pInitialData = nullptr;
    }
    if (vkCreatePipelineCache(device, &info, nullptr, &cache) != VK_SUCCESS) cache = VK_NULL_HANDLE;
    return 0;
  }

  VkResult create(VkDevice device, const VkGraphicsPipelineCreateInfo& info, VkPipeline* pipeline) {
    // Vulkan does the internal locking for parallel pipeline creation.
    std::shared_lock lock(mutex);
    return vkCreateGraphicsPipelines(device, cache, 1, &info, nullptr, pipeline);
  }

  size_t save(VkDevice device, const VkPhysicalDeviceProperties& gpu) {
    std::vector<uint8_t> bytes;
    size_t size = 0;
    {
      std::unique_lock lock(mutex);
      if (!cache || vkGetPipelineCacheData(device, cache, &size, nullptr) != VK_SUCCESS ||
          size <= sizeof(VkPipelineCacheHeaderVersionOne) || size > limit) return 0;
      bytes.resize(size);
      if (vkGetPipelineCacheData(device, cache, &size, bytes.data()) != VK_SUCCESS ||
          !compatible(bytes.data(), size, gpu)) return 0;
    }
    // Keep driver and file I/O separate. Interrupted writes leave the
    // previous complete cache intact.
    auto* f = std::fopen(pending, "wb");
    if (!f) return 0;
    const bool full = std::fwrite(bytes.data(), 1, size, f) == size;
    if (std::fclose(f) == 0 && full && std::rename(pending, file) == 0) return size;
    std::remove(pending);
    return 0;
  }

  void close(VkDevice device) {
    std::unique_lock lock(mutex);
    if (cache) vkDestroyPipelineCache(device, cache, nullptr);
    cache = VK_NULL_HANDLE;
  }
};
} // namespace outrun::rotate
