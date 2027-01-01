#pragma once
// Shared by the Android renderer and the on-device, game-independent compatibility test.
// Include Vulkan (or volk) first. Sets are immutable for the lifetime of a submission.
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace outrun::rotate {
constexpr unsigned kUnits = 16;
struct Material {
  std::array<VkImageView, kUnits> flat{}, volume{}, cube{};
  std::array<VkSampler, kUnits> sampler{};
  bool operator==(const Material&) const = default;
};

struct DrawBuffers {
  VkBuffer buffer;
  VkDeviceSize offsets[3];  // VS, PS and shared constants
  VkDeviceSize ranges[3];
};

struct Bindings {
  static constexpr unsigned batch = 128;
  VkDevice device{};
  std::vector<VkDescriptorPool> pools;
  unsigned cursor{};
  // Reuse descriptors across repeated materials, including A/B/A draws.
  // Cache entries are valid only until the submission fence for this slot.
  static constexpr unsigned cacheSize = 256;
  std::array<VkDescriptorSet, cacheSize> cached{};
  std::array<Material, cacheSize> keys{};
  VkDescriptorSet uniformSet{};
  VkBuffer uniformBuffer{};

  static unsigned bucket(const Material& m) {
    size_t hash = 0;
    for (unsigned i = 0; i < kUnits; ++i) {
      hash = hash * 31 + std::hash<VkImageView>{}(m.flat[i]);
      hash = hash * 31 + std::hash<VkSampler>{}(m.sampler[i]);
    }
    return ((hash >> 4) ^ (hash >> 16)) % cacheSize;
  }

  Bindings() = default;
  Bindings(const Bindings&) = delete;
  Bindings& operator=(const Bindings&) = delete;
  ~Bindings() { release(); }

  void release() {
    for (auto pool : pools) vkDestroyDescriptorPool(device, pool, nullptr);
    pools.clear();
    device = VK_NULL_HANDLE;
    cached.fill(VK_NULL_HANDLE);
    uniformSet = VK_NULL_HANDLE;
    cursor = 0;
  }
  // The caller must wait for this slot's submission fence first.
  VkResult recycle() {
    const unsigned used = (cursor + batch - 1) / batch;
    for (unsigned i = 0; i < used; ++i) {
      auto r = vkResetDescriptorPool(device, pools[i], 0);
      if (r != VK_SUCCESS) return r;
    }
    cursor = 0;
    cached.fill(VK_NULL_HANDLE);
    uniformSet = VK_NULL_HANDLE;
    return VK_SUCCESS;
  }

  VkResult bind(VkDevice d, VkCommandBuffer cmd, VkPipelineLayout layout,
                VkDescriptorSetLayout textures, VkDescriptorSetLayout constants,
                const Material& material, const DrawBuffers& buffers) {
    if (device && device != d) return VK_ERROR_INITIALIZATION_FAILED;
    device = d;
    const unsigned index = bucket(material);
    const bool reuse = cached[index] && keys[index] == material;
    if (uniformSet && uniformBuffer != buffers.buffer) return VK_ERROR_INITIALIZATION_FAILED;
    uint32_t offsets[3];
    for (unsigned i = 0; i < 3; ++i) {
      if (buffers.offsets[i] > UINT32_MAX) return VK_ERROR_INITIALIZATION_FAILED;
      offsets[i] = uint32_t(buffers.offsets[i]);
    }
    VkDescriptorSet sets[] = {cached[index], uniformSet};
    if (reuse) {
      vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 2, sets, 3, offsets);
      return VK_SUCCESS;
    }
    const unsigned page = cursor / batch;
    if (page == pools.size()) {
      const VkDescriptorPoolSize sizes[] = {
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, batch * kUnits * 3},
        {VK_DESCRIPTOR_TYPE_SAMPLER, batch * kUnits},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 3}
      };
      VkDescriptorPoolCreateInfo ci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
      ci.maxSets = batch + 1;
      ci.poolSizeCount = 3;
      ci.pPoolSizes = sizes;
      VkDescriptorPool pool{};
      auto result = vkCreateDescriptorPool(d, &ci, nullptr, &pool);
      if (result != VK_SUCCESS) return result;
      pools.push_back(pool);
    }
    VkDescriptorSetLayout layouts[] = {textures, constants};
    VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    alloc.descriptorPool = pools[page];
    alloc.descriptorSetCount = uniformSet ? 1 : 2;
    alloc.pSetLayouts = layouts;
    auto result = vkAllocateDescriptorSets(d, &alloc, sets);
    if (result != VK_SUCCESS) return result;
    ++cursor;
    VkWriteDescriptorSet writes[7]{};
    VkDescriptorBufferInfo ranges[3];
    if (!uniformSet) {
      uniformSet = sets[1];
      uniformBuffer = buffers.buffer;
      for (unsigned i = 0; i < 3; ++i) {
        ranges[i] = {buffers.buffer, 0, buffers.ranges[i]};
        writes[4+i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sets[1], i, 0,
                       1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, nullptr, &ranges[i], nullptr};
      }
    }
    VkDescriptorImageInfo images[4][kUnits];
    {
      for (unsigned i = 0; i < kUnits; ++i) {
        images[0][i] = {VK_NULL_HANDLE, material.flat[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        images[1][i] = {VK_NULL_HANDLE, material.volume[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        images[2][i] = {VK_NULL_HANDLE, material.cube[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        images[3][i] = {material.sampler[i], VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
      }
      for (unsigned i = 0; i < 4; ++i)
        writes[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sets[0], i, 0,
                       kUnits, i == 3 ? VK_DESCRIPTOR_TYPE_SAMPLER : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                       images[i], nullptr, nullptr};
      cached[index] = sets[0];
      keys[index] = material;
    }
    vkUpdateDescriptorSets(d, cursor == 1 ? 7 : 4, writes, 0, nullptr);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 2, sets, 3, offsets);
    return VK_SUCCESS;
  }
};
}  // namespace outrun::rotate
