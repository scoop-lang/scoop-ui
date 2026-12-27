#include "../shared/graphics.h"
#include "include/gpu/ganesh/GrBackendSurface.h"
#include "include/gpu/ganesh/SkSurfaceGanesh.h"
#include "include/gpu/ganesh/gl/GrGLAssembleInterface.h"
#include "include/gpu/ganesh/gl/GrGLBackendSurface.h"
#include "include/gpu/ganesh/gl/GrGLDirectContext.h"
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <mutex>
#if defined(__ANDROID__)
#include <dlfcn.h>
#endif

namespace {
EGLDisplay systemDisplay() {
  static std::mutex mutex;
  static EGLDisplay display = EGL_NO_DISPLAY;
  std::lock_guard lock(mutex);
  if (display != EGL_NO_DISPLAY)
    return display;
  const EGLDisplay candidate = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  EGLint major, minor;
  if (candidate == EGL_NO_DISPLAY || !eglInitialize(candidate, &major, &minor))
    return EGL_NO_DISPLAY;
  if (major < 1 || (major == 1 && minor < 4))
    return EGL_NO_DISPLAY;
  // EGL_DEFAULT_DISPLAY is shared with the OS; retain it for the process
  // lifetime.
  display = candidate;
  return display;
}
} // namespace

struct SGGLState {
  EGLDisplay display = EGL_NO_DISPLAY;
  EGLConfig config = nullptr;
  EGLContext native = EGL_NO_CONTEXT;
  EGLSurface pbuffer = EGL_NO_SURFACE;
  sk_sp<GrDirectContext> context;
  SGDevice device;

  bool activate(EGLSurface surface = EGL_NO_SURFACE) {
    if (native == EGL_NO_CONTEXT || (context && context->abandoned()))
      return false;
#if defined(__ANDROID__)
    // Context-only resources (e.g. recorded drawings) can use the active
    // window. Never retain a borrowed surface across activations.
    if (eglGetCurrentContext() == native && eglGetCurrentDisplay() == display) {
      const EGLSurface draw = eglGetCurrentSurface(EGL_DRAW);
      if (draw != EGL_NO_SURFACE &&
          (surface == EGL_NO_SURFACE || surface == draw) &&
          eglGetCurrentSurface(EGL_READ) == draw)
        return true;
    }
    if (surface == EGL_NO_SURFACE)
      surface = pbuffer;
#else
    if (surface == EGL_NO_SURFACE)
      surface = pbuffer;
    if (eglGetCurrentContext() == native &&
        eglGetCurrentSurface(EGL_DRAW) == surface)
      return true;
#endif
    if (eglMakeCurrent(display, surface, surface, native))
      return true;
    if (context)
      context->abandonContext();
    return false;
  }

  bool close() {
    bool ok = true;
    if (native != EGL_NO_CONTEXT) {
      // Teardown must not depend on a borrowed window still being usable.
      ok = activate(pbuffer);
      if (context) {
        if (ok) {
          ok = device.flushAndSubmit(context.get(), GrSyncCpu::kYes);
          context->releaseResourcesAndAbandonContext();
        } else {
          context->abandonContext();
        }
        context.reset();
      }
      if (eglGetCurrentContext() == native)
        ok = eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE,
                            EGL_NO_CONTEXT) &&
             ok;
      ok = eglDestroyContext(display, native) && ok;
      native = EGL_NO_CONTEXT;
    }
    if (pbuffer != EGL_NO_SURFACE) {
      ok = eglDestroySurface(display, pbuffer) && ok;
      pbuffer = EGL_NO_SURFACE;
    }
    display = EGL_NO_DISPLAY;
    return ok;
  }
  ~SGGLState() { close(); }
};

extern "C" {
bool scoop_graphics_gles_activate(SGObject *object) {
  return !object->gl || object->gl->activate(object->glSurface);
}

SGContext *scoop_graphics_egl_context() {
  try {
    auto gl = std::make_shared<SGGLState>();
    gl->display = systemDisplay();
    if (gl->display == EGL_NO_DISPLAY)
      return nullptr;
    if (!eglBindAPI(EGL_OPENGL_ES_API))
      return nullptr;
    const EGLint attributes[] = {EGL_RENDERABLE_TYPE,
                                 EGL_OPENGL_ES3_BIT,
                                 EGL_SURFACE_TYPE,
                                 EGL_WINDOW_BIT | EGL_PBUFFER_BIT,
                                 EGL_RED_SIZE,
                                 8,
                                 EGL_GREEN_SIZE,
                                 8,
                                 EGL_BLUE_SIZE,
                                 8,
                                 EGL_ALPHA_SIZE,
                                 8,
                                 EGL_STENCIL_SIZE,
                                 8,
                                 EGL_NONE};
    EGLint count = 0;
    if (!eglChooseConfig(gl->display, attributes, &gl->config, 1, &count) ||
        count != 1)
      return nullptr;
    const EGLint pbufferAttributes[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
    gl->pbuffer =
        eglCreatePbufferSurface(gl->display, gl->config, pbufferAttributes);
    if (gl->pbuffer == EGL_NO_SURFACE)
      return nullptr;
    const EGLint contextAttributes[] = {EGL_CONTEXT_CLIENT_VERSION, 3,
                                        EGL_NONE};
    gl->native = eglCreateContext(gl->display, gl->config, EGL_NO_CONTEXT,
                                  contextAttributes);
    if (!gl->activate())
      return nullptr;
    auto interface =
        GrGLMakeAssembledGLESInterface(nullptr, [](void *, const char *name) {
          auto proc = eglGetProcAddress(name);
#if defined(__ANDROID__)
          // Core GLES symbols may be absent from eglGetProcAddress.
          if (!proc)
            proc = reinterpret_cast<decltype(proc)>(dlsym(RTLD_DEFAULT, name));
#endif
          return proc;
        });
    gl->context = GrDirectContexts::MakeGL(std::move(interface));
    if (!gl->context)
      return nullptr;
    auto result = std::make_unique<SGContext>();
    result->context = gl->context;
    gl->device = {3, gl->display, gl->native, nullptr, nullptr, 0};
    result->device = gl->device;
    result->gl = std::move(gl);
    return result.release();
  } catch (...) {
    return nullptr;
  }
}

#include "targets.inc"
}
