#include "renderer.h"
#include <new>

namespace {
struct Acquired {
  void *pointer;
  int32_t status;
};
void release(ScoopEglSurface value) {
  if (value.window)
    releaseWindow(static_cast<WindowRef *>(value.window));
}
bool matches(SSHRenderer *renderer, ScoopEglSurface value) {
  return value.drawable && value.width == renderer->width &&
         value.height == renderer->height && value.scale == renderer->scale &&
         value.generation != renderer->rejected;
}
int install(SSHRenderer *renderer, ScoopEglSurface value) {
  if (renderer->generation == value.generation &&
      renderer->surface != EGL_NO_SURFACE) {
    release(value);
    return 1;
  }
  if (ssh_retire_surface(renderer) < 0) {
    release(value);
    return -1;
  }
  renderer->nativeWindow = static_cast<WindowRef *>(value.window);
  renderer->generation = value.generation;
  renderer->surface = eglCreateWindowSurface(
      renderer->display, renderer->config,
      reinterpret_cast<EGLNativeWindowType>(value.window), nullptr);
  if (renderer->surface != EGL_NO_SURFACE)
    return 1;
  auto error = eglGetError();
  renderer->rejected = value.generation;
  ssh_retire_surface(renderer);
  return error == EGL_BAD_NATIVE_WINDOW || error == EGL_BAD_SURFACE ? 0 : -1;
}
} // namespace
int ssh_retire_surface(SSHRenderer *renderer) {
  int result = 1;
  if (renderer->surface != EGL_NO_SURFACE) {
    if (eglGetCurrentSurface(EGL_DRAW) == renderer->surface ||
        eglGetCurrentSurface(EGL_READ) == renderer->surface)
      if (!eglMakeCurrent(renderer->display, EGL_NO_SURFACE, EGL_NO_SURFACE,
                          EGL_NO_CONTEXT))
        result = -1;
    if (!eglDestroySurface(renderer->display, renderer->surface))
      result = -1;
    renderer->surface = EGL_NO_SURFACE;
  }
  if (renderer->nativeWindow) {
    releaseWindow(renderer->nativeWindow);
    renderer->nativeWindow = nullptr;
  }
  return result;
}
extern "C" {
void *scoop_surface_egl_create(void *window, void *display, void *config,
                               SSHCallback callback, void *data) {
  auto *renderer = new (std::nothrow) SSHRenderer;
  if (!renderer)
    return nullptr;
  renderer->window = window;
  renderer->display = display;
  renderer->config = config;
  renderer->callback = callback;
  renderer->data = data;
  if (!scoop_window_egl_claim_renderer(window, renderer, [](void *value) {
        return ssh_retire_surface(static_cast<SSHRenderer *>(value));
      })) {
    delete renderer;
    return nullptr;
  }
  try {
    if (ssh_clock_install(
            renderer,
            static_cast<ClockLoop *>(scoop_window_egl_event_loop(window))) == 1)
      return renderer;
  } catch (...) {
    scoop_window_egl_release_renderer(window, renderer);
    delete renderer;
    return nullptr;
  }
  scoop_window_egl_release_renderer(window, renderer);
  delete renderer;
  return nullptr;
}
int32_t scoop_surface_egl_configure(void *pointer, int32_t width,
                                    int32_t height, double scale) {
  auto *renderer = static_cast<SSHRenderer *>(pointer);
  if (renderer->closed || width < 0 || height < 0 || scale <= 0)
    return -1;
  renderer->width = width;
  renderer->height = height;
  renderer->scale = scale;
  return 1;
}
bool scoop_surface_egl_needs_drain(void *pointer) {
  auto *renderer = static_cast<SSHRenderer *>(pointer);
  if (renderer->surface == EGL_NO_SURFACE)
    return false;
  auto value = scoop_window_egl_acquire_surface(renderer->window);
  bool changed = value.generation != renderer->generation;
  release(value);
  return changed;
}
int32_t scoop_surface_egl_demand(void *pointer, bool required, bool visible) {
  auto *renderer = static_cast<SSHRenderer *>(pointer);
  auto value = scoop_window_egl_acquire_surface(renderer->window);
  bool drawable = visible && matches(renderer, value);
  release(value);
  return ssh_clock_demand(renderer, required, drawable);
}
Acquired scoop_surface_egl_acquire(void *pointer) {
  auto *renderer = static_cast<SSHRenderer *>(pointer);
  if (!ssh_clock_acquire(renderer))
    return {nullptr, 0};
  auto value = scoop_window_egl_acquire_surface(renderer->window);
  if (!matches(renderer, value)) {
    release(value);
    ssh_clock_release(renderer);
    return {nullptr, 0};
  }
  int result = install(renderer, value);
  if (result != 1) {
    ssh_clock_release(renderer);
    return {nullptr, result};
  }
  auto *frame = new (std::nothrow) SSHFrame{renderer, renderer->generation};
  if (!frame)
    ssh_clock_release(renderer);
  return {frame, frame ? 1 : -1};
}
void *scoop_surface_egl_frame_surface(void *pointer) {
  return static_cast<SSHFrame *>(pointer)->renderer->surface;
}
int32_t scoop_surface_egl_frame_current(void *pointer) {
  auto *frame = static_cast<SSHFrame *>(pointer);
  auto *renderer = frame->renderer;
  return !renderer->closed && frame->generation == renderer->generation &&
         scoop_window_egl_surface_current(renderer->window, frame->generation);
}
int32_t scoop_surface_egl_present(void *pointer) {
  auto *frame = static_cast<SSHFrame *>(pointer);
  if (!scoop_surface_egl_frame_current(frame))
    return 0;
  auto *renderer = frame->renderer;
  if (eglSwapBuffers(renderer->display, renderer->surface))
    return 1;
  auto error = eglGetError();
  if (error == EGL_BAD_SURFACE || error == EGL_BAD_NATIVE_WINDOW) {
    renderer->rejected = frame->generation;
    return 0;
  }
  return -1;
}
void scoop_surface_egl_frame_close(void *pointer) {
  auto *frame = static_cast<SSHFrame *>(pointer);
  ssh_clock_release(frame->renderer);
  delete frame;
}
int32_t scoop_surface_egl_close(void *pointer) {
  auto *renderer = static_cast<SSHRenderer *>(pointer);
  if (renderer->inFrame)
    return -1;
  int result = ssh_retire_surface(renderer);
  scoop_window_egl_release_renderer(renderer->window, renderer);
  renderer->window = nullptr;
  ssh_clock_close(renderer);
  return result;
}
}
