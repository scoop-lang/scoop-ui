#ifndef SCOOP_SURFACE_HMOS_RENDERER_H
#define SCOOP_SURFACE_HMOS_RENDERER_H
#include <EGL/egl.h>
#include <cstdint>
#include <native_window/external_window.h>
#include <scoop_window_hmos.h>
#include <uv.h>

using SSHCallback = int32_t (*)(void *, int32_t);
struct SSHRenderer {
  void *window = nullptr;
  EGLDisplay display = EGL_NO_DISPLAY;
  EGLConfig config = nullptr;
  EGLSurface surface = EGL_NO_SURFACE;
  OHNativeWindow *nativeWindow = nullptr;
  uint64_t generation = 0, rejected = UINT64_MAX;
  int32_t width = 0, height = 0;
  double scale = 1;
  SSHCallback callback = nullptr;
  void *data = nullptr;
  uv_async_t async{};
  // Protected by the frame clock lock when accessed from VSync.
  bool closed = false, wanted = false, drawable = false, ready = false,
       inFrame = false;
};
struct SSHFrame {
  SSHRenderer *renderer;
  uint64_t generation;
};
int ssh_clock_install(SSHRenderer *renderer, uv_loop_t *loop);
int ssh_clock_demand(SSHRenderer *renderer, bool wanted, bool drawable);
bool ssh_clock_acquire(SSHRenderer *renderer);
void ssh_clock_release(SSHRenderer *renderer);
void ssh_clock_close(SSHRenderer *renderer);
int ssh_retire_surface(SSHRenderer *renderer);
#endif
