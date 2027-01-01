#include <volk.h>
#include "rotate/vulkan_bindings.h"
#include <cassert>
#include <unordered_set>
#include <unordered_map>

using namespace outrun::rotate;
static uintptr_t nextHandle = 1;
static unsigned allocated, updates, destroyed;
static VkDescriptorSet uniforms;
static VkImageView expected;
static VkSampler expected_sampler;
static std::unordered_set<VkDescriptorSet> recorded;
static std::unordered_map<VkDescriptorSet, VkImageView> contents;
static std::unordered_map<VkDescriptorSet, VkSampler> samplers;
static bool fail;

PFN_vkCreateDescriptorPool vkCreateDescriptorPool = [](VkDevice, const VkDescriptorPoolCreateInfo*,
    const VkAllocationCallbacks*, VkDescriptorPool* result) {
  *result = reinterpret_cast<VkDescriptorPool>(nextHandle++);
  return VK_SUCCESS;
};
PFN_vkDestroyDescriptorPool vkDestroyDescriptorPool = [](VkDevice, VkDescriptorPool, const VkAllocationCallbacks*) {
  ++destroyed;
};
PFN_vkAllocateDescriptorSets vkAllocateDescriptorSets = [](VkDevice, const VkDescriptorSetAllocateInfo* info,
    VkDescriptorSet* sets) {
  if (fail) return VK_ERROR_OUT_OF_POOL_MEMORY;
  for (unsigned i = 0; i < info->descriptorSetCount; ++i) {
    sets[i] = reinterpret_cast<VkDescriptorSet>(nextHandle++);
    ++allocated;
  }
  return VK_SUCCESS;
};
PFN_vkUpdateDescriptorSets vkUpdateDescriptorSets = [](VkDevice, uint32_t count,
    const VkWriteDescriptorSet* writes, uint32_t, const VkCopyDescriptorSet*) {
  assert(count == (uniforms ? 4 : 7));
  if (!uniforms) uniforms = writes[4].dstSet;
  for (unsigned i = 0; i < count; ++i) assert(!recorded.contains(writes[i].dstSet));
  contents[writes[0].dstSet] = writes[0].pImageInfo[0].imageView;
  samplers[writes[3].dstSet] = writes[3].pImageInfo[kUnits-1].sampler;
  ++updates;
};
PFN_vkCmdBindDescriptorSets vkCmdBindDescriptorSets = [](VkCommandBuffer, VkPipelineBindPoint, VkPipelineLayout,
    uint32_t, uint32_t count, const VkDescriptorSet* sets, uint32_t n, const uint32_t* offsets) {
  assert(count == 2 && sets[1] == uniforms && n == 3 && offsets[1] == 256);
  assert(contents.at(sets[0]) == expected);
  assert(samplers.at(sets[0]) == expected_sampler);
  recorded.insert(sets[0]);
  recorded.insert(sets[1]);
};

int main() {
  Bindings heap;
  Material m;
  DrawBuffers buffers{(VkBuffer)1, {0, 256, 512}, {16, 16, 16}};
  auto draw = [&](uintptr_t view) {
    expected = m.flat[0] = reinterpret_cast<VkImageView>(view);
    return heap.bind((VkDevice)1, {}, {}, {}, {}, m, buffers);
  };
  auto fence = [&]() {
    recorded.clear();
    assert(heap.recycle() == VK_SUCCESS);
  };
  fail = true;
  assert(draw(1) == VK_ERROR_OUT_OF_POOL_MEMORY);
  fail = false;
  // Deliberate collisions, with a second page of overflow.
  for (unsigned i = 1; i <= 300; ++i) assert(draw(i) == VK_SUCCESS);
  assert(allocated == 301 && updates == 300);
  assert(draw(2) == VK_SUCCESS && updates == 300);
  fence();
  for (unsigned i = 1; i <= 300; ++i) assert(draw(i) == VK_SUCCESS);
  assert(allocated == 301 && updates == 596);
  fence();
  assert(draw(1) == VK_SUCCESS && updates == 596);
  ++m.imageId[0]; // Same handle, new underlying image
  assert(draw(1) == VK_SUCCESS && updates == 597);
  assert(draw(1) == VK_SUCCESS && updates == 597);
  // An aligned sampler handle in the last slot is the only difference.
  for (uintptr_t handle : {0x4000u, 0x5000u, 0x4000u}) {
    expected_sampler = m.sampler.back() = reinterpret_cast<VkSampler>(handle);
    assert(draw(1) == VK_SUCCESS);
  }
  assert(updates == 599);
  buffers.offsets[2] = uint64_t(UINT32_MAX) + 1;
  assert(draw(1) == VK_ERROR_INITIALIZATION_FAILED);
  heap.release();
  assert(destroyed == 3);
}
