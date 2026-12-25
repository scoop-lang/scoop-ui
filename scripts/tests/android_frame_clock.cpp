/*
Run from the repository root with an installed Scoop SDK, the NDK LLVM bin
directory in NDK_BIN and an ARM64 device selected by ANDROID_SERIAL.

(
set -eu
out=$(mktemp)
"$NDK_BIN/aarch64-linux-android30-clang++" -std=c++17 -O2 -static-libstdc++ \
  -Wall -Wextra -Werror -I"$SCOOP_SYSROOT/share/scoop/include" \
  -Isrc/scoop.window/native/egl/include -Isrc/scoop.surface/native/egl \
  scripts/tests/android_frame_clock.cpp \
  src/scoop.surface/native/android/clock.cpp -landroid -o "$out"
device_adb() { adb -s "$ANDROID_SERIAL" "$@"; }
dir=$(device_adb shell mktemp -d /data/local/tmp/scoop-clock.XXXXXXXX)
trap 'rm -f "$out"; device_adb shell "rm -f $dir/probe && rmdir $dir"' EXIT
device_adb push "$out" "$dir/probe"
device_adb shell "chmod 700 $dir/probe && $dir/probe"
)
*/
#include "renderer.h"
#include <android/looper.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <scoop_rt.h>

// The callback is native, so there is no managed thread to attach.
extern "C" bool scoop_rt_attach_foreign_thread() { return false; }

#define CHECK(test)                                                            \
  do {                                                                         \
    if (!(test)) {                                                             \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #test);                  \
      std::exit(1);                                                            \
    }                                                                          \
  } while (false)

// Observe a real refresh even when the renderer should receive no notification.
static void tick(AChoreographer *clock) {
  using namespace std::chrono;
  bool done = false;
  AChoreographer_postFrameCallback64(
      clock, [](int64_t, void *data) { *static_cast<bool *>(data) = true; },
      &done);
  const auto limit = steady_clock::now() + seconds(3);
  while (!done) {
    CHECK(steady_clock::now() < limit);
    CHECK(ALooper_pollOnce(100, nullptr, nullptr, nullptr) !=
          ALOOPER_POLL_ERROR);
  }
}

int main() {
  CHECK(ALooper_prepare(ALOOPER_PREPARE_ALLOW_NON_CALLBACKS));
  auto *r = new SSHRenderer;
  CHECK(ssh_clock_install(r, nullptr) == 1);
  auto *clock = r->clock;
  int draws = 0;
  r->data = &draws;
  r->callback = [](void *data, int32_t event) {
    CHECK(event == 1);
    ++*static_cast<int *>(data);
    return 1;
  };

  CHECK(ssh_clock_demand(r, true, true) == 1 && r->pending);
  CHECK(ssh_clock_demand(r, true, true) == 1 && !ssh_clock_acquire(r));
  tick(clock);
  CHECK(draws == 1 && r->ready && !r->pending);
  CHECK(ssh_clock_acquire(r) && r->pending && !ssh_clock_acquire(r));
  ssh_clock_release(r);

  // Input arrives after the preposted callback. Only the owner queues a redraw.
  CHECK(ssh_clock_demand(r, false, true) == 1);
  tick(clock);
  CHECK(draws == 1 && r->ready && !r->pending && !ssh_clock_acquire(r));
  CHECK(ssh_clock_demand(r, false, true) == 1 && r->ready);
  tick(clock);
  CHECK(ssh_clock_demand(r, true, true) == 2);
  CHECK(ssh_clock_demand(r, true, true) == 1 && !r->pending && draws == 1);
  CHECK(ssh_clock_acquire(r) && r->pending);
  ssh_clock_release(r);
  tick(clock);
  CHECK(draws == 2 && r->ready);

  // Cancel a delivered opportunity, then hide and close with callbacks pending.
  CHECK(ssh_clock_demand(r, false, true) == 1 && !r->ready);
  CHECK(ssh_clock_demand(r, true, true) == 1 && r->pending);
  CHECK(ssh_clock_demand(r, true, false) == 1);
  tick(clock);
  CHECK(draws == 2 && !r->pending && !r->ready && !ssh_clock_acquire(r));
  CHECK(ssh_clock_demand(r, true, true) == 1 && r->pending);
  tick(clock);
  CHECK(draws == 3 && r->ready);
  CHECK(ssh_clock_demand(r, true, false) == 1 && !r->ready);
  CHECK(ssh_clock_demand(r, true, true) == 1 && r->pending);
  ssh_clock_close(r);
  tick(clock);
  CHECK(draws == 3);
  std::puts("Android frame clock passed");
}
