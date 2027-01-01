#include "rotate/constant_cache.h"
#include <cassert>
#include <random>
#include <vector>

int main() {
  outrun::rotate::ConstantCache cache;
  std::mt19937_64 rnd(0x58410968);
  for (int pass = 0; pass < 5; ++pass) {
    std::vector<uint64_t> keys;
    for (unsigned i = 0; i < 8192; ++i) {
      auto key = i < 64 ? i * 4096ull : rnd();
      assert(cache.find(key) == cache.end());
      cache[key] = i;
      keys.push_back(key);
    }
    for (unsigned i = 0; i < keys.size(); ++i) {
      assert(cache.find(keys[i])->second == i);
      cache[keys[i]] += 1;
      assert(cache.find(keys[i])->second == i + 1);
    }
    cache.clear();
    for (auto k : keys) assert(cache.find(k) == cache.end());
  }
}
