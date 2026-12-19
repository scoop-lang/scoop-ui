#include "../shared/graphics.h"
#include "include/gpu/ganesh/GrBackendSurface.h"
#include "include/gpu/ganesh/SkSurfaceGanesh.h"
#include "include/gpu/ganesh/gl/GrGLBackendSurface.h"
#include "include/gpu/ganesh/gl/GrGLDirectContext.h"
// The pinned Skia header still tests the old Emscripten version macro.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-pragma"
#include "include/gpu/ganesh/gl/GrGLInterface.h"
#pragma clang diagnostic pop
#include "include/gpu/ganesh/gl/GrGLMakeWebGLInterface.h"
#include <GLES3/gl3.h>
#include <emscripten.h>
#include <emscripten/html5.h>

// Use the actual element, including canvases without an id or in a shadow tree.
// Each Emscripten instance has its own GL registry and a single current
// context.
// clang-format off
EM_JS_DEPS(scoop_webgl, "$GL");
EM_JS(int, register_canvas, (), {
  const w = Module["scoopWindow"];
  if (!w.canvas)
    return 0;
  if (w.webgl)
    return -1;
  const options = {
    majorVersion : 2,
    alpha : true,
    premultipliedAlpha : true,
    depth : false,
    stencil : true,
    antialias : false,
    preserveDrawingBuffer : false,
    enableExtensionsByDefault : true
  };
  let gl;
  try {
    gl = w.canvas.getContext("webgl2", options);
  } catch (_) {
    return 0;
  }
  if (!gl)
    return 0;
  // The element is now bound. A later failure must not trigger a 2D retry.
  try {
    const actual = gl.getContextAttributes();
    if (!actual?.alpha || !actual.premultipliedAlpha || !actual.stencil ||
        typeof gl.texStorage2D !== "function")
      return -2;
    // Ganesh queries the unmasked vendor and renderer if the extension exists.
    gl.getExtension("WEBGL_debug_renderer_info");
    const handle = GL.registerContext(gl, options);
    if (!handle)
      return -3;
    w.webgl = gl;
    return handle;
  } catch (_) {
    return -3;
  }
});

EM_JS(void, unregister_canvas, (),
      { Module["scoopWindow"].webgl = undefined; });

EM_JS(int, buffer_matches, (int width, int height), {
  const w = Module["scoopWindow"];
  return !!w.webgl && !w.glLost && !w.webgl.isContextLost() &&
    w.webgl.drawingBufferWidth === width && w.webgl.drawingBufferHeight === height;
});
// clang-format on

namespace {
void release_handle(int handle) {
  emscripten_webgl_make_context_current(0);
  emscripten_webgl_destroy_context(handle);
  unregister_canvas();
}

struct WebContext final : SGContext {
  int handle;
  explicit WebContext(int h) : handle(h) {}
  bool lost() const { return emscripten_is_webgl_context_lost(handle); }
  ~WebContext() override {
    if (context) {
      if (lost())
        context->abandonContext();
      else
        context->releaseResourcesAndAbandonContext();
      context.reset();
    }
    release_handle(handle);
  }
};

struct WebTarget final : SGTarget {
  SGTarget display;
  bool prepareWrite() override {
    if (context->abandoned())
      return false;
    surface->getCanvas()->clear(SK_ColorTRANSPARENT);
    return true;
  }
};
} // namespace

extern "C" {
int32_t scoop_graphics_webgl_register() { return register_canvas(); }

WebContext *scoop_graphics_webgl_context(int handle) {
  std::unique_ptr<WebContext> result;
  try {
    result = std::make_unique<WebContext>(handle);
    if (emscripten_webgl_make_context_current(handle) !=
        EMSCRIPTEN_RESULT_SUCCESS)
      return nullptr;
    auto gl = GrGLInterfaces::MakeWebGL();
    if (!gl)
      return nullptr;
    result->context = GrDirectContexts::MakeGL(std::move(gl));
    return result->context ? result.release() : nullptr;
  } catch (...) {
    if (!result)
      release_handle(handle);
    return nullptr;
  }
}

bool scoop_graphics_webgl_lost(WebContext *context) { return context->lost(); }

void scoop_graphics_webgl_abandon(WebContext *context) {
  context->context->abandonContext();
}

WebTarget *scoop_graphics_webgl_target(WebContext *owner, int width,
                                       int height) {
  try {
    if (owner->context->abandoned() || !buffer_matches(width, height))
      return nullptr;
    auto result = std::make_unique<WebTarget>();
    result->context = owner->context;
    result->external = false;
    auto &display = result->display;
    display.context = owner->context;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    GLint samples = 0, stencil = 0;
    glGetIntegerv(GL_SAMPLES, &samples);
    glGetIntegerv(GL_STENCIL_BITS, &stencil);
    owner->context->resetContext();
    GrGLFramebufferInfo info = {0, GL_RGBA8};
    auto backend =
        GrBackendRenderTargets::MakeGL(width, height, samples, stencil, info);
    display.surface = SkSurfaces::WrapBackendRenderTarget(
        owner->context.get(), backend, kBottomLeft_GrSurfaceOrigin,
        kRGBA_8888_SkColorType, SkColorSpace::MakeSRGB(), nullptr);
    if (!display.surface)
      return nullptr;
    result->surface = SkSurfaces::RenderTarget(
        owner->context.get(), skgpu::Budgeted::kYes, sg_info(width, height));
    return result->surface ? result.release() : nullptr;
  } catch (...) {
    return nullptr;
  }
}

int32_t scoop_graphics_target_submit(SGTarget *, bool);

int32_t scoop_graphics_webgl_present(WebTarget *target) {
  try {
    auto &surface = target->surface;
    if (target->context->abandoned() ||
        !buffer_matches(surface->width(), surface->height()))
      return -1;
    SkPaint paint;
    paint.setBlendMode(SkBlendMode::kSrc);
    surface->draw(target->display.surface->getCanvas(), 0, 0,
                  SkSamplingOptions(), &paint);
    auto success = scoop_graphics_target_submit(&target->display, false);
    if (!buffer_matches(surface->width(), surface->height()))
      return -1;
    return success;
  } catch (...) {
    return 0;
  }
}
}
