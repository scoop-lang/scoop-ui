#include "../egl/renderer.h"
#include <scoop_rt.h>

namespace {
void frame(int64_t, void *data) {
  auto *renderer = static_cast<SSHRenderer *>(data);
  renderer->pending = false;
  if (renderer->closed) {
    // AChoreographer does not expose a cancellation operation. The final
    // outstanding callback owns the renderer, with no live managed pointers.
    delete renderer;
    return;
  }
  if (!renderer->drawable || renderer->inFrame || renderer->ready)
    return;
  // Input for this refresh can arrive after the native frame callback.
  // Keep one opportunity without waking an idle window or posting again.
  renderer->ready = true;
  if (!renderer->wanted)
    return;
  scoop_rt_attach_foreign_thread();
  renderer->dispatching = true;
  int result = renderer->callback(renderer->data, 1);
  renderer->dispatching = false;
  if (renderer->closed) {
    if (!renderer->pending)
      delete renderer;
  } else if (!result)
    ssh_clock_demand(renderer, false, false);
}

void requestFrame(SSHRenderer *renderer) {
  if (!renderer->pending) {
    renderer->pending = true;
    AChoreographer_postFrameCallback64(renderer->clock, frame, renderer);
  }
}
} // namespace

int ssh_clock_install(SSHRenderer *renderer, ClockLoop *) {
  renderer->clock = AChoreographer_getInstance();
  return renderer->clock ? 1 : -1;
}

int ssh_clock_demand(SSHRenderer *renderer, bool wanted, bool drawable) {
  const bool wasWanted = renderer->wanted;
  renderer->wanted = wanted;
  renderer->drawable = drawable;
  if (!drawable || (wasWanted && !wanted)) {
    renderer->ready = false;
  } else if (wanted && !renderer->inFrame) {
    if (!renderer->ready)
      requestFrame(renderer);
    else if (!wasWanted)
      return 2; // The owner can queue a redraw without waiting another refresh.
  }
  return 1;
}

bool ssh_clock_acquire(SSHRenderer *renderer) {
  if (!renderer->ready || !renderer->wanted || renderer->inFrame)
    return false;
  renderer->ready = false;
  renderer->inFrame = true;
  // Subscribe before painting and swapping can consume the rest of this tick.
  requestFrame(renderer);
  return true;
}

void ssh_clock_release(SSHRenderer *renderer) { renderer->inFrame = false; }

void ssh_clock_close(SSHRenderer *renderer) {
  renderer->closed = true;
  renderer->callback = nullptr;
  renderer->data = nullptr;
  if (!renderer->pending && !renderer->dispatching)
    delete renderer;
}
