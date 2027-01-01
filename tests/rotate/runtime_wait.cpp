// Link this probe to the Rotate SDK and run against the installed game's
// shared libraries. No game code, files or access to saves are needed.
#include <rex/thread.h>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <ctime>

using namespace std::chrono;
using namespace rex::thread;

static double ThreadMs() {
  timespec ts{};
  if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) != 0) std::abort();
  return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

int main() {
  auto a = Event::CreateAutoResetEvent(false);
  auto b = Event::CreateAutoResetEvent(false);
  WaitHandle* handles[] = {a.get(), b.get()};
  for (bool alertable : {false, true}) {
    assert(Wait(a.get(), alertable, 0ms) == WaitResult::kTimeout);
    b->Set();
    assert(SignalAndWait(a.get(), b.get(), alertable, 20ms) == WaitResult::kSuccess);
    assert(Wait(a.get(), alertable) == WaitResult::kSuccess);
    assert(Wait(b.get(), alertable, 1ms) == WaitResult::kTimeout);
    b->Set();
    auto any = WaitAny(handles, 2, alertable, 20ms);
    assert(any.first == WaitResult::kSuccess && any.second == 1);
    assert(WaitAll(handles, 2, alertable, 2ms) == WaitResult::kTimeout);
    a->Set();
    b->Set();
    assert(WaitAll(handles, 2, alertable) == WaitResult::kSuccess);
    std::thread signal([&] {
      std::this_thread::sleep_for(2ms);
      a->Set();
    });
    assert(Wait(a.get(), alertable, 1s) == WaitResult::kSuccess);
    signal.join();
    assert(Wait(a.get(), alertable, 0ms) == WaitResult::kTimeout);
  }
  // Match the idle command reader. Measure CPU time separately from wall
  // time so a delayed wake cannot masquerade as polling.
  const auto start = steady_clock::now();
  const double cpu = ThreadMs();
  for (int i = 0; i < 100; ++i)
    assert(Wait(a.get(), true, 5ms) == WaitResult::kTimeout);
  const double used = ThreadMs() - cpu;
  const auto elapsed = steady_clock::now() - start;
  assert(elapsed >= 500ms);
  std::printf("100 alertable waits of 5 ms, %.2f ms elapsed, %.2f ms thread CPU\n",
              duration<double, std::milli>(elapsed).count(), used);
}
