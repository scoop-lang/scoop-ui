#include "graphics.h"

namespace {
struct NativeCanvasBorrow final : SGObject {
  SkCanvas *canvas;
  SkAutoCanvasRestore restore;
  explicit NativeCanvasBorrow(SkCanvas *value)
      : canvas(value), restore(value, true) {}
};
} // namespace

extern "C" {
SGCanvas *scoop_graphics_canvas_external(SkCanvas *canvas, double width,
                                         double height) {
  try {
    return canvas ? new SGCanvas(canvas, SkRect::MakeWH(width, height)) : nullptr;
  } catch (...) {
    return nullptr;
  }
}
bool scoop_graphics_canvas_has_surface(SGCanvas *value) {
  return value->surface != nullptr;
}
SGCanvas *scoop_graphics_canvas_scope(SGCanvas *value) {
  try {
    return new SGCanvas(*value);
  } catch (...) {
    return nullptr;
  }
}
void *scoop_graphics_canvas_borrow(SGCanvas *value, bool independentTiles) {
  try {
    if (value->recording && !independentTiles)
      value->recording->independentTiles = false;
    return new NativeCanvasBorrow(value->canvas);
  } catch (...) {
    return nullptr;
  }
}
SkCanvas *scoop_graphics_canvas_pointer(void *borrow) {
  return static_cast<NativeCanvasBorrow *>(borrow)->canvas;
}
}
