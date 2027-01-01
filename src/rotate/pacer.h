#pragma once
#include <algorithm>
#include <chrono>

namespace outrun::rotate {

// Give back a small overrun on the following frame. The Rotate screen can
// present at most one picture per refresh. Never schedule an earlier wake
// than that or try to catch up a pause.
inline std::chrono::steady_clock::time_point NextWake(
    std::chrono::steady_clock::time_point due,
    std::chrono::steady_clock::time_point now, int limit, bool recover) {
  using namespace std::chrono;
  const nanoseconds period(1'000'000'000 / limit);
  if (!recover || due == steady_clock::time_point{} || now - due >= period)
    return now + period;
  return std::max(due + period, now + nanoseconds(1'000'000'000 / 60));
}

}  // namespace outrun::rotate
