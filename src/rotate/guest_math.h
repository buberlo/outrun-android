#pragma once
#include <arm_neon.h>
#include <cstdint>
#include <cstring>

namespace outrun::rotate {
// Return the number of bytes processed, leaving any trailing words for
// the caller. Source and destination can both be unaligned.
inline uint32_t copy_vectors(uint8_t* dst, const uint8_t* src, uint32_t bytes) {
  const uint32_t end = bytes & ~15u;
  for (uint32_t i = 0; i < end; i += 16)
    vst1q_u8(dst + i, vrev32q_u8(vld1q_u8(src + i)));
  return end;
}

inline float32x4_t load_row(const uint8_t* src) {
  return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(src)));
}

// Read and write exactly three guest floats, even at the end of a page.
// The generated vector routines use separate operations and two reciprocal
// refinements. Keep their order, including the fallback for zero W.
template <bool point>
inline void transform3(uint8_t* dst, const uint8_t* src, const uint8_t* matrix) {
#pragma clang fp contract(off)
  uint8x16_t xyz = vdupq_n_u8(0);
  std::memcpy(&xyz, src, 12);
  const auto v = vreinterpretq_f32_u8(vrev32q_u8(xyz));
  auto r = vmulq_laneq_f32(load_row(matrix + 32), v, 2);
  if constexpr (point) r = vaddq_f32(r, load_row(matrix + 48));
  r = vaddq_f32(vmulq_laneq_f32(load_row(matrix + 16), v, 1), r);
  r = vaddq_f32(vmulq_laneq_f32(load_row(matrix), v, 0), r);
  if constexpr (point) {
    const float w = vgetq_lane_f32(r, 3);
    const float initial = 1.0f / w;
    const float step = initial * -(w * initial - 1.0f) + initial;
    const float refined = step * -(w * step - 1.0f) + step;
    r = vmulq_n_f32(r, step == step ? refined : initial);
  }
  const auto result = vrev32q_u8(vreinterpretq_u8_f32(r));
  std::memcpy(dst, &result, 12);
}

// Xbox matrices are row major and big endian. Group each four-term sum
// exactly as the generated DPPS reduction does. Keep both inputs alive for
// in-place products and avoid fused multiply-add rounding differences.
inline void multiply_matrix(uint8_t* dst, const uint8_t* a, const uint8_t* b) {
#pragma clang fp contract(off)
  float32x4_t left[4], right[4];
  for (int i = 0; i != 4; ++i) {
    left[i] = load_row(a + i * 16);
    right[i] = load_row(b + i * 16);
  }
  for (int i = 0; i != 4; ++i) {
    const auto xy = vaddq_f32(vmulq_laneq_f32(right[0], left[i], 0), vmulq_laneq_f32(right[1], left[i], 1));
    const auto zw = vaddq_f32(vmulq_laneq_f32(right[2], left[i], 2), vmulq_laneq_f32(right[3], left[i], 3));
    vst1q_u8(dst + i * 16, vrev32q_u8(vreinterpretq_u8_f32(vaddq_f32(xy, zw))));
  }
}

// A changed row marks that group of four registers and all preceding
// groups dirty (the original signed arithmetic shift of the top bit).
inline uint64_t update_vectors(uint8_t* dst, const uint8_t* src, uint32_t first, uint32_t count) {
  uint64_t dirty = 0;
  for (uint32_t i = 0; i < count; ++i, dst += 16, src += 16) {
    const auto row = vld1q_u8(src);
    if (vmaxvq_u8(veorq_u8(row, vld1q_u8(dst)))) {
      vst1q_u8(dst, row);
      dirty = UINT64_MAX << (63 - (first + i) / 4);
    }
  }
  return dirty;
}
} // namespace outrun::rotate
