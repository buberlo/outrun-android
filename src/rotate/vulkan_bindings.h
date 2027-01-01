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
  // A driver may reuse a destroyed image view's handle. Texture assignments
  // get a new identity even when the numeric handle and slot stay the same.
  std::array<uint64_t, kUnits> imageId{};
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
  // Each frame slot has its own cache. Never update a set already recorded
  // in this submission. Busy hash buckets spill to separate storage.
  static constexpr unsigned cacheSize = 512;
  std::array<VkDescriptorSet, cacheSize> cached{};
  std::array<Material, cacheSize> keys{};
  std::array<bool, cacheSize> inUse{};
  std::vector<VkDescriptorSet> spill;
  unsigned usedSpill{};
  VkDescriptorSet uniformSet{};
  VkBuffer uniformBuffer{};

  static unsigned bucket(const Material& m) {
    size_t hash = 0;
    for (unsigned i = 0; i < kUnits; ++i) {
      hash = hash * 31 + m.imageId[i];
      hash = hash * 31 + std::hash<VkSampler>{}(m.sampler[i]);
    }
    return (hash ^ (hash >> 9) ^ (hash >> 20)) % cacheSize;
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
    inUse.fill(false);
    spill.clear();
    usedSpill = 0;
    cursor = 0;
  }
  // The caller must wait for this slot's submission fence first.
  VkResult recycle() {
    inUse.fill(false);
    usedSpill = 0;
    return VK_SUCCESS;
  }

  VkResult allocate(VkDevice d, VkDescriptorSetLayout textures, VkDescriptorSetLayout constants,
                    VkDescriptorSet* sets) {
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
    const auto result = vkAllocateDescriptorSets(d, &alloc, sets);
    if (result == VK_SUCCESS) ++cursor;
    return result;
  }

  // The slot's pipeline layout, uniform buffer, ranges, fallback views and
  // sampler objects are fixed until release(). Only dynamic offsets change.
  VkResult bind(VkDevice d, VkCommandBuffer cmd, VkPipelineLayout layout,
                VkDescriptorSetLayout textures, VkDescriptorSetLayout constants,
                const Material& material, const DrawBuffers& buffers) {
    if ((device && device != d) || (uniformSet && uniformBuffer != buffers.buffer))
      return VK_ERROR_INITIALIZATION_FAILED;
    device = d;
    uint32_t offsets[3];
    for (unsigned i = 0; i < 3; ++i) {
      if (buffers.offsets[i] > UINT32_MAX) return VK_ERROR_INITIALIZATION_FAILED;
      offsets[i] = uint32_t(buffers.offsets[i]);
    }
    const unsigned first = bucket(material);
    unsigned index = cacheSize;
    for (unsigned i = 0; i < 4; ++i) {
      const unsigned p = (first + i) % cacheSize;
      if (!cached[p]) { index = p; break; }
      if (keys[p] == material) {
        inUse[p] = true;
        const VkDescriptorSet sets[] = {cached[p], uniformSet};
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 2, sets, 3, offsets);
        return VK_SUCCESS;
      }
      if (!inUse[p] && index == cacheSize) index = p;
    }
    if (index == cacheSize && usedSpill == spill.size()) spill.push_back(VK_NULL_HANDLE);
    auto& target = index == cacheSize ? spill[usedSpill] : cached[index];
    VkDescriptorSet sets[] = {target, uniformSet};
    if (!target) {
      auto result = allocate(d, textures, constants, sets);
      if (result != VK_SUCCESS) return result;
      target = sets[0];
    }
    if (index == cacheSize) ++usedSpill;
    else {
      inUse[index] = true;
      keys[index] = material;
    }
    const bool firstUniform = !uniformSet;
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
    }
    vkUpdateDescriptorSets(d, firstUniform ? 7 : 4, writes, 0, nullptr);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 2, sets, 3, offsets);
    return VK_SUCCESS;
  }
};
}  // namespace outrun::rotate
