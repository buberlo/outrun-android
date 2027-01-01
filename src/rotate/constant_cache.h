#pragma once
#include <array>
#include <cstdint>
#include <unordered_map>

namespace outrun::rotate {
// Constant block hashes already have uniform low bits. Reserve a small
// contiguous index for this submission, retaining every colliding block.
class ConstantCache {
  struct Entry {
    uint64_t first;
    uint64_t second;
  };
  static constexpr unsigned slots = 4096;
  std::array<Entry, slots> data{};
  std::array<uint32_t, slots> stamp{};
  uint32_t generation = 1;
  std::unordered_map<uint64_t, Entry> spill;
  unsigned index(uint64_t key) const {
    for (unsigned i = 0; i < 8; ++i) {
      const auto pos = unsigned(key + i) & (slots - 1);
      if (stamp[pos] != generation || data[pos].first == key) return pos;
    }
    return slots;
  }

 public:
  const Entry* end() const { return nullptr; }
  const Entry* find(uint64_t key) const {
    const auto i = index(key);
    if (i < slots) return stamp[i] == generation ? &data[i] : nullptr;
    auto it = spill.find(key);
    return it == spill.end() ? nullptr : &it->second;
  }
  uint64_t& operator[](uint64_t key) {
    const auto i = index(key);
    if (i == slots) return spill.try_emplace(key, Entry{key, 0}).first->second.second;
    if (stamp[i] != generation) {
      stamp[i] = generation;
      data[i] = {key, 0};
    }
    return data[i].second;
  }
  void clear() {
    if (++generation == 0) {
      stamp.fill(0);
      generation = 1;
    }
    if (!spill.empty()) spill.clear();
  }
};
} // namespace outrun::rotate
