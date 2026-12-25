#include "../egl/renderer.h"
#include <scoop_rt.h>
#include <algorithm>
#include <mutex>
#include <native_vsync/native_vsync.h>
#include <new>
#include <vector>

namespace {
struct FrameClock {
  std::mutex mutex;
  OH_NativeVSync *vsync = nullptr;
  std::vector<SSHRenderer *> renderers;
  bool pending = false;
};
// NativeVSync has no cancellation/drain contract. Only this process-lifetime
// receiver is passed to it; per-window callbacks are retired under its lock.
FrameClock &frameClock() {
  static auto *value = new FrameClock;
  return *value;
}
void frame(long long, void *pointer) {
  auto &value = *static_cast<FrameClock *>(pointer);
  std::lock_guard lock(value.mutex);
  value.pending = false;
  for (auto *renderer : value.renderers) {
    if (!renderer->closed && renderer->wanted && renderer->drawable &&
        !renderer->inFrame) {
      renderer->ready = true;
      uv_async_send(&renderer->async);
    }
  }
}
void notify(uv_async_t *handle) {
  auto *renderer = static_cast<SSHRenderer *>(handle->data);
  SSHCallback callback;
  void *data;
  {
    auto &value = frameClock();
    std::lock_guard lock(value.mutex);
    if (renderer->closed || !renderer->wanted || !renderer->ready)
      return;
    callback = renderer->callback;
    data = renderer->data;
  }
  if (callback) {
    scoop_rt_attach_foreign_thread();
    if (!callback(data, 1))
      ssh_clock_demand(renderer, false, false);
  }
}
} // namespace
int ssh_clock_install(SSHRenderer *renderer, uv_loop_t *loop) {
  auto &value = frameClock();
  std::lock_guard lock(value.mutex);
  if (!value.vsync) {
    value.vsync = OH_NativeVSync_Create("scoop.surface", 13);
    if (!value.vsync)
      return -1;
  }
  // Reserve before initializing a handle whose close is asynchronous.
  value.renderers.reserve(value.renderers.size() + 1);
  if (uv_async_init(loop, &renderer->async, notify))
    return -1;
  renderer->async.data = renderer;
  value.renderers.push_back(renderer);
  return 1;
}
int ssh_clock_demand(SSHRenderer *renderer, bool wanted, bool drawable) {
  auto &value = frameClock();
  std::lock_guard lock(value.mutex);
  if (renderer->closed)
    return wanted ? -1 : 1;
  renderer->wanted = wanted;
  renderer->drawable = drawable;
  if (!wanted || !drawable)
    renderer->ready = false;
  if (!wanted || !drawable || renderer->ready || renderer->inFrame ||
      value.pending)
    return 1;
  value.pending = true;
  if (OH_NativeVSync_RequestFrame(value.vsync, frame, &value)) {
    value.pending = false;
    return -1;
  }
  return 1;
}
bool ssh_clock_acquire(SSHRenderer *renderer) {
  auto &value = frameClock();
  std::lock_guard lock(value.mutex);
  if (renderer->closed || renderer->inFrame || !renderer->wanted ||
      !renderer->ready)
    return false;
  renderer->ready = false;
  renderer->inFrame = true;
  return true;
}
void ssh_clock_release(SSHRenderer *renderer) {
  auto &value = frameClock();
  std::lock_guard lock(value.mutex);
  renderer->inFrame = false;
}
void ssh_clock_close(SSHRenderer *renderer) {
  auto &value = frameClock();
  std::lock_guard lock(value.mutex);
  renderer->closed = true;
  renderer->wanted = renderer->drawable = renderer->ready = false;
  renderer->callback = nullptr;
  renderer->data = nullptr;
  value.renderers.erase(
      std::remove(value.renderers.begin(), value.renderers.end(), renderer),
      value.renderers.end());
  uv_close(reinterpret_cast<uv_handle_t *>(&renderer->async),
           [](uv_handle_t *handle) {
             delete static_cast<SSHRenderer *>(handle->data);
           });
}
