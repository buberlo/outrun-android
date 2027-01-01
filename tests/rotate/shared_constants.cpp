#include "rotate/shared_constants.h"
#include <cassert>
#include <random>

using outrun::rotate::SharedConstants;

int main() {
  static_assert(sizeof(SharedConstants) == 48 && SharedConstants::size == 512);
  std::mt19937 rng(37);
  std::array<uint8_t, 514> output;
  for (int n = 0; n < 10000; ++n) {
    SharedConstants block;
    uint32_t reference[128]{};
    for (unsigned i = 0; i < 64; ++i) reference[i] = i % 16;
    const unsigned mask = rng();
    for (unsigned i = 0; i < 16; ++i) {
      // The old fixed-array path assigned every used unit back to its index.
      if ((mask >> i) & 1) reference[i] = reference[16+i] = reference[32+i] = reference[48+i] = i;
    }
    for (unsigned i = 0; i < 12; ++i) {
      if ((rng() & 1) || i >= 8) reference[64+i] = block.words[i] = rng();
    }
    output.fill(0xBE);
    block.upload(output.data()+1);
    assert(output.front() == 0xBE && output.back() == 0xBE);
    assert(!std::memcmp(output.data()+1, reference, sizeof(reference)));
  }
}
