#pragma once
#include <array>
#include <cstdint>
#include <cstring>

namespace outrun::rotate {

// FixedUnits maps each descriptor array to slots 0..15. Only c16..c18
// vary per draw. Keep the shader ABI (32 float4 registers) on upload.
struct SharedConstants {
  static constexpr size_t offset = 64;
  static constexpr size_t size = 128 * sizeof(uint32_t);
  static constexpr auto slots = [] {
    std::array<uint32_t, offset> indices{};
    for (unsigned i = 0; i < offset; ++i) indices[i] = i % 16;
    return indices;
  }();
  alignas(16) uint32_t words[12]{};

  void upload(uint8_t* dst) const {
    constexpr size_t prefix = offset * sizeof(uint32_t);
    std::memcpy(dst, slots.data(), prefix);
    std::memcpy(dst + prefix, words, sizeof(words));
    std::memset(dst + prefix + sizeof(words), 0, size - prefix - sizeof(words));
  }
};
}  // namespace outrun::rotate
