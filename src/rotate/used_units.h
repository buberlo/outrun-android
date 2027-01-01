#pragma once
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace outrun::rotate {

// FixedUnits gives DXC constant array subscripts. Read their union once per
// compiled shader. A shader with indirect indexing keeps the full 16 slots.
inline uint16_t UsedUnits(std::span<const uint8_t> module) {
  constexpr uint16_t all = 0xffff;
  if (module.size() < 20 || module.size() % 4) return all;
  auto word = [&](size_t i) {
    uint32_t v;
    std::memcpy(&v, module.data() + i * 4, sizeof(v));
    return v;
  };
  if (word(0) != 0x07230203 || word(3) == 0 || word(3) > 65536) return all;
  constexpr uint8_t unknown = 16, heap = 17;
  std::vector<uint8_t> ids(word(3), unknown);
  uint16_t mask = 0;
  bool has_heap = false;
  const size_t n = module.size() / 4;
  for (size_t i = 5; i < n;) {
    const uint32_t len = word(i) >> 16;
    const auto op = uint16_t(word(i));
    if (!len || i + len > n) return all;
    if (op == 43 && len == 4) {  // OpConstant
      if (word(i + 2) >= ids.size()) return all;
      if (word(i + 3) < 16) ids[word(i + 2)] = uint8_t(word(i + 3));
    } else if (op == 59 && len >= 4 && word(i + 3) == 0) { // OpVariable UniformConstant
      if (word(i + 2) >= ids.size()) return all;
      ids[word(i + 2)] = heap;
      has_heap = true;
    } else if (op == 65 || op == 66) { // OpAccessChain, OpInBoundsAccessChain
      if (len < 5 || word(i + 3) >= ids.size()) return all;
      if (ids[word(i + 3)] == heap) {
        if (len != 5 || word(i + 4) >= ids.size()) return all;
        const auto unit = ids[word(i + 4)];
        if (unit >= 16) return all;
        mask |= uint16_t(1u << unit);
      }
    } else if (op == 67 || op == 70) { // Pointer arithmetic
      return all;
    } else if (op == 61 || op == 83 || op == 57) { // Load, copy or pass the entire array
      for (uint32_t j = 3; j < len; ++j) {
        const auto id = word(i + j);
        if (id < ids.size() && ids[id] == heap) return all;
      }
    }
    i += len;
  }
  return !mask && has_heap ? all : mask;
}

} // namespace outrun::rotate
