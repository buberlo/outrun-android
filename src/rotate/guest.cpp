#include "generated/default/outrun_init.h"
#include "guest_math.h"
#include <rex/hook.h>
#include <rex/logging.h>
#include <cstdlib>
#include <algorithm>

namespace {
bool verify() {
  static const bool enabled = std::getenv("OUTRUN_ROTATE_VERIFY") != nullptr;
  return enabled;
}

void compare(const char* name, unsigned& calls, bool equal) {
  if (!equal && calls != UINT32_MAX) {
    REXLOG_ERROR("Rotate {} mismatch after {} calls", name, calls);
    calls = UINT32_MAX;
  }
  if (calls != UINT32_MAX && ++calls % 100000 == 0)
    REXLOG_INFO("Rotate {} matched {} calls", name, calls);
}
} // namespace

template <bool point, typename Original>
static void transform(PPCContext& ctx, uint8_t* base, Original original) {
  const uint32_t out = ctx.r3.u32, v = ctx.r4.u32, m = ctx.r5.u32;
  if ((out & 3) || out > 0xfffffff4u || v > 0xfffffff4u || m > 0xffffffc0u)
    return original(ctx, base);
  ctx.fpscr.enableFlushMode();
  if (verify()) {
    uint8_t expected[12];
    outrun::rotate::transform3<point>(expected, base + v, base + m);
    original(ctx, base);
    static thread_local unsigned calls;
    compare(point ? "point" : "normal", calls, !std::memcmp(expected, base + out, 12));
    return;
  }
  outrun::rotate::transform3<point>(base + out, base + v, base + m);
}

REX_HOOK_RAW(sub_822A7D88) { transform<true>(ctx, base, __imp__sub_822A7D88); }
REX_HOOK_RAW(sub_822A7F30) { transform<false>(ctx, base, __imp__sub_822A7F30); }

REX_HOOK_RAW(sub_822A8120) {
  const uint32_t out = ctx.r3.u32, a = ctx.r4.u32, b = ctx.r5.u32;
  if ((out & 3) || out > 0xffffffc0u || a > 0xffffffc0u || b > 0xffffffc0u)
    return __imp__sub_822A8120(ctx, base);
  ctx.fpscr.enableFlushMode();
  if (verify()) {
    uint8_t expected[64];
    outrun::rotate::multiply_matrix(expected, base + a, base + b);
    __imp__sub_822A8120(ctx, base);
    static thread_local unsigned calls;
    compare("matrix", calls, !std::memcmp(expected, base + out, 64));
    return;
  }
  outrun::rotate::multiply_matrix(base + out, base + a, base + b);
}

REX_HOOK_RAW(sub_820E2BC8) {
  const uint32_t first = ctx.r3.u32, source = ctx.r4.u32, count = ctx.r5.u32;
  if (first >= 256 || !count || count > 256 - first || uint64_t(source) + 16 * count > UINT64_C(0x100000000))
    return __imp__sub_820E2BC8(ctx, base);
  const uint32_t target = REX_LOAD_U32(0x82659be4u) + first * 16;
  const uint32_t dev = REX_LOAD_U32(0x8265cc74u);
  if (!dev || target != dev + 1920 + first * 16)
    return __imp__sub_820E2BC8(ctx, base);
  if (verify()) {
    uint8_t expected[4096];
    std::memcpy(expected, base + target, count * 16);
    const auto flags = REX_LOAD_U64(dev) | outrun::rotate::update_vectors(expected, base + source, first, count);
    __imp__sub_820E2BC8(ctx, base);
    static thread_local unsigned calls;
    compare("constants", calls, !std::memcmp(expected, base + target, count * 16) && flags == REX_LOAD_U64(dev));
    return;
  }
  if (auto mask = outrun::rotate::update_vectors(base + target, base + source, first, count))
    REX_STORE_U64(dev, REX_LOAD_U64(dev) | mask);
  ctx.r3.u64 += count;
  ctx.r4.u64 += count * 16;
  ctx.r5.u64 = target + count * 16;
  ctx.ctr.u64 = 0;
}

REX_HOOK_RAW(sub_824B1960) {
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32, n = ctx.r5.u32;
  if ((dst > src ? dst - src : src - dst) < n ||
      uint64_t(std::max(src, dst)) + n > UINT64_C(0x100000000))
    return __imp__sub_824B1960(ctx, base);
  std::memcpy(base + dst, base + src, n);
}
