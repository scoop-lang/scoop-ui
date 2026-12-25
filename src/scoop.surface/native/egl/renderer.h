#ifndef SCOOP_SURFACE_EGL_RENDERER_H
#define SCOOP_SURFACE_EGL_RENDERER_H
#include <EGL/egl.h>
#include <cstdint>

#include <scoop_window_egl.h>
#if defined(__ANDROID__)
#include <android/choreographer.h>
#include <android/native_window.h>
using WindowRef = ANativeWindow;
using ClockLoop = void;
inline void releaseWindow(WindowRef *view) { ANativeWindow_release(view); }
#else
#include <native_window/external_window.h>
#include <uv.h>
using WindowRef = OHNativeWindow;
using ClockLoop = uv_loop_t;
inline void releaseWindow(WindowRef *view) {
  OH_NativeWindow_NativeObjectUnreference(view);
}
#endif

using SSHCallback = int32_t (*)(void *, int32_t);
struct SSHRenderer {
  void *window = nullptr;
  EGLDisplay display = EGL_NO_DISPLAY;
  EGLConfig config = nullptr;
  EGLSurface surface = EGL_NO_SURFACE;
  WindowRef *nativeWindow = nullptr;
  uint64_t generation = 0, rejected = UINT64_MAX;
  int32_t width = 0, height = 0;
  double scale = 1;
  SSHCallback callback = nullptr;
  void *data = nullptr;
#if defined(__ANDROID__)
  AChoreographer *clock = nullptr;
  bool pending = false, dispatching = false;
#else
  uv_async_t async{};
#endif
  // Protected by the frame clock lock when accessed from VSync.
  bool closed = false, wanted = false, drawable = false, ready = false,
       inFrame = false;
};
struct SSHFrame {
  SSHRenderer *renderer;
  uint64_t generation;
};
int ssh_clock_install(SSHRenderer *renderer, ClockLoop *loop);
int ssh_clock_demand(SSHRenderer *renderer, bool wanted, bool drawable);
bool ssh_clock_acquire(SSHRenderer *renderer);
void ssh_clock_release(SSHRenderer *renderer);
void ssh_clock_close(SSHRenderer *renderer);
int ssh_retire_surface(SSHRenderer *renderer);
#endif
