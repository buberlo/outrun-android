#include "rotate/guest_math.h"
#include <array>
#include <bit>
#include <cassert>
#include <random>

using namespace outrun::rotate;
using Matrix = std::array<uint8_t, 64>;

static void put(Matrix& m, int i, float f) {
  const auto be = __builtin_bswap32(std::bit_cast<uint32_t>(f));
  std::memcpy(m.data() + 4 * i, &be, 4);
}

int main() {
#pragma clang fp contract(off)
  std::mt19937 rnd(0x58410968);
  for (uint32_t len = 0; len <= 4096; len += 4) {
    std::array<uint8_t, 4112> src{}, dst{}, expected{};
    for (uint32_t i = 0; i < len; ++i) src[i + 3] = uint8_t(rnd());
    const uint32_t done = copy_vectors(dst.data() + 1, src.data() + 3, len);
    assert(done == len / 16 * 16);
    for (uint32_t i = 0; i < done; ++i) expected[i + 1] = src[(i ^ 3) + 3];
    assert(expected == dst);
  }
  std::uniform_real_distribution<float> number(-1000, 1000);
  for (int n = 0; n != 10000; ++n) {
    Matrix left{}, right{}, result{};
    float a[16], b[16];
    for (int i = 0; i != 16; ++i) {
      put(left, i, a[i] = number(rnd));
      put(right, i, b[i] = number(rnd));
    }
    if (n == 0) for (int i = 3; i < 16; i += 4) put(right, i, b[i] = 0);
    for (bool point : {false, true}) {
      Matrix expected = left, actual = left;
      auto coord = [&](int i) {
        float r = b[i + 8] * a[2];
        if (point) r += b[i + 12];
        r = a[1] * b[i + 4] + r;
        return a[0] * b[i] + r;
      };
      const float w = coord(3);
      float inv = 1.f / w;
      float next = inv * -(w * inv - 1.f) + inv;
      if (next == next) inv = next * -(w * next - 1.f) + next;
      for (int i = 0; i < 3; ++i) put(expected, i, point ? coord(i) * inv : coord(i));
      if (point) transform3<true>(actual.data(), actual.data(), right.data());
      else transform3<false>(actual.data(), actual.data(), right.data());
      assert(actual == expected);
    }
    for (int i = 0; i != 16; ++i) {
      auto prod = [&](int k) { return a[(i & ~3) + k] * b[4 * k + (i & 3)]; };
      put(result, i, (prod(0) + prod(1)) + (prod(2) + prod(3)));
    }
    auto copy = left;
    multiply_matrix(copy.data(), copy.data(), right.data());
    assert(copy == result);
    multiply_matrix(right.data(), left.data(), right.data());
    assert(right == result);
  }
  std::array<uint8_t, 4096> src{}, dst{};
  for (int n = 0; n != 256; ++n) {
    src[16 * n + rnd() % 16]++;
    assert(update_vectors(dst.data(), src.data(), 0, 256) == (UINT64_MAX << (63 - n / 4)));
    assert(src == dst);
    assert(update_vectors(dst.data(), src.data(), 0, 256) == 0);
    dst[16 * n]++;
    assert(update_vectors(dst.data() + 16 * n, src.data() + 16 * n, n, 1) == (UINT64_MAX << (63 - n / 4)));
  }
}
