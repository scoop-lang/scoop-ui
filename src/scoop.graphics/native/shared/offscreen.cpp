#include "graphics.h"

extern "C" {
SGTarget *scoop_graphics_offscreen_create(SGCanvas *source, int32_t width,
                                          int32_t height) {
  try {
    if (!source->surface)
      return nullptr;
    auto result = std::make_unique<SGTarget>();
    result->context = source->context.ganesh;
#if defined(__EMSCRIPTEN__) && defined(SK_GRAPHITE)
    result->graphite = source->context.graphite;
#endif
    result->device = source->device;
    result->gl = source->gl;
    result->external = false;
    result->surface = source->surface->makeSurface(width, height);
    return result->surface ? result.release() : nullptr;
  } catch (...) {
    return nullptr;
  }
}
SGImage *scoop_graphics_target_composite_snapshot(SGTarget *target) {
  try {
    auto image = target->snapshot();
    return image
               ? new SGImage(std::move(image), target->resources(), target->gl)
               : nullptr;
  } catch (...) {
    return nullptr;
  }
}
}
