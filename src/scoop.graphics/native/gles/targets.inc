// Included by the platform EGL implementation after SGGLState is defined.
void *scoop_graphics_gles_display(SGContext *context) {
  return context->gl->display;
}
void *scoop_graphics_gles_config(SGContext *context) {
  return context->gl->config;
}
void *scoop_graphics_gles_native(SGContext *context) {
  return context->gl->native;
}

SGTarget *scoop_graphics_gles_target(SGContext *context, void *surface,
                                     int32_t width, int32_t height) {
  try {
    auto result = std::make_unique<SGTarget>();
    result->context = context->context;
    result->device = context->device;
    result->gl = context->gl;
    result->glSurface = surface;
    if (!result->gl->activate(surface))
      return nullptr;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
#ifdef __OHOS__
    // Framebuffer zero uses this EGLConfig. The Harmony emulator's GL
    // stencil/sample queries can disagree with the configuration.
    EGLint stencil = 0, samples = 0;
    if (!eglGetConfigAttrib(result->gl->display, result->gl->config,
                            EGL_STENCIL_SIZE, &stencil) ||
        !eglGetConfigAttrib(result->gl->display, result->gl->config,
                            EGL_SAMPLES, &samples))
      return nullptr;
#else
    GLint stencil = 0, samples = 0;
    glGetIntegerv(GL_STENCIL_BITS, &stencil);
    glGetIntegerv(GL_SAMPLES, &samples);
#endif
    context->context->resetContext();
    GrGLFramebufferInfo info = {0, GL_RGBA8};
    auto backend =
        GrBackendRenderTargets::MakeGL(width, height, samples, stencil, info);
    result->surface = SkSurfaces::WrapBackendRenderTarget(
        context->context.get(), backend, kBottomLeft_GrSurfaceOrigin,
        kRGBA_8888_SkColorType, SkColorSpace::MakeSRGB(), nullptr);
    return result->surface ? result.release() : nullptr;
  } catch (...) {
    return nullptr;
  }
}

SGTarget *scoop_graphics_gles_offscreen(SGContext *context, int32_t width,
                                        int32_t height) {
  try {
    auto result = std::make_unique<SGTarget>();
    result->context = context->context;
    result->device = context->device;
    result->gl = context->gl;
    result->external = false;
    if (!result->gl->activate())
      return nullptr;
    result->surface = SkSurfaces::RenderTarget(
        context->context.get(), skgpu::Budgeted::kYes, sg_info(width, height));
    return result->surface ? result.release() : nullptr;
  } catch (...) {
    return nullptr;
  }
}

int32_t scoop_graphics_gles_drain(SGContext *context) {
  try {
    return context->gl->activate() &&
           context->device.flushAndSubmit(context->context.get(),
                                          GrSyncCpu::kYes);
  } catch (...) {
    return 0;
  }
}
int32_t scoop_graphics_gles_close(SGContext *context) {
  try {
    return context->gl->close();
  } catch (...) {
    return 0;
  }
}
