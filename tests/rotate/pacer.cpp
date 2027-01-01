#include "rotate/pacer.h"
#include <cassert>

using namespace std::chrono;
using outrun::rotate::NextWake;

int main() {
  const steady_clock::time_point t(1s);
  const auto period = nanoseconds(1'000'000'000 / 34);
  assert(NextWake({}, t, 34, true) == t + period);
  assert(NextWake(t, t + 5ms, 34, false) == t + 5ms + period);
  assert(NextWake(t, t + 5ms, 34, true) == t + period);
  assert(NextWake(t, t + 200ms, 34, true) == t + 200ms + period);
  for (int fps = 30; fps < 60; ++fps) {
    for (int delay = 0; delay < 100; ++delay) {
      auto now = t + milliseconds(delay);
      auto next = NextWake(t, now, fps, true);
      assert(next >= now + nanoseconds(1'000'000'000 / 60));
      assert(next <= now + nanoseconds(1'000'000'000 / fps));
    }
  }
}
