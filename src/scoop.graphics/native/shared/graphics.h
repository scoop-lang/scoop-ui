#pragma once

#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkContourMeasure.h"
#include "include/core/SkData.h"
#include "include/core/SkImage.h"
#include "include/core/SkImageFilter.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkPicture.h"
#include "include/core/SkPictureRecorder.h"
#include "include/core/SkRRect.h"
#include "include/core/SkSurface.h"
#include "include/gpu/ganesh/GrDirectContext.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

struct SGPoint {
  double x, y;
};
struct SGRect {
  double x, y, width, height;
};
struct SGColor {
  double red, green, blue, alpha;
};
struct SGTransform {
  double a, b, c, d, tx, ty;
};
struct SGSample {
  int32_t found;
  SGPoint position, tangent;
};
struct SGBounds {
  int32_t found;
  SGRect rect;
};

struct SGGLState;
struct SGObject {
  std::shared_ptr<SGGLState> gl;
  void *glSurface = nullptr;
  virtual ~SGObject() = default;
};
struct SGRRectRing {
  SkRRect outer, inner;
};
struct SGPath : SGObject {
  SkPath path;
  std::shared_ptr<const SGRRectRing> ring;
  explicit SGPath(SkPath p, std::shared_ptr<const SGRRectRing> r = {})
      : path(std::move(p)), ring(std::move(r)) {}
};
struct SGBuilder : SGObject {
  SkPathBuilder path;
  std::array<SkRRect, 2> roundRects;
  int roundRectCount = 0;
  bool ringChecked = false;
  std::shared_ptr<const SGRRectRing> ring;
  void invalidateRoundRects(bool reset = false) {
    roundRectCount = reset ? 0 : -1;
    ringChecked = false;
    ring.reset();
  }
  void addRoundRect(const SkRRect &rect) {
    ringChecked = false;
    ring.reset();
    if (roundRectCount >= 0 && roundRectCount < 2)
      roundRects[roundRectCount++] = rect;
    else
      roundRectCount = -1;
  }
};
struct SGMeasure : SGObject {
  std::vector<sk_sp<SkContourMeasure>> contours;
  double length = 0;
};
struct SGPaint : SGObject {
  SkPaint paint;
  std::vector<SkColor4f> colors;
  std::vector<float> positions;
};
struct SGImage : SGObject {
  sk_sp<GrDirectContext> context;
  sk_sp<SkImage> image;
  explicit SGImage(sk_sp<SkImage> i, sk_sp<GrDirectContext> c = nullptr,
                   std::shared_ptr<SGGLState> state = {})
      : context(std::move(c)), image(std::move(i)) {
    gl = std::move(state);
  }
};
struct SGDrawing : SGObject {
  sk_sp<GrDirectContext> context;
  sk_sp<SkPicture> picture;
  bool independentTiles;
  SGDrawing(sk_sp<SkPicture> p, sk_sp<GrDirectContext> c, bool tiles,
            std::shared_ptr<SGGLState> state = {})
      : context(std::move(c)), picture(std::move(p)), independentTiles(tiles) {
    gl = std::move(state);
  }
};
struct SGFilter : SGObject {
  sk_sp<GrDirectContext> context;
  sk_sp<SkImageFilter> filter;
  explicit SGFilter(sk_sp<SkImageFilter> f, sk_sp<GrDirectContext> c = nullptr,
                    std::shared_ptr<SGGLState> state = {})
      : context(std::move(c)), filter(std::move(f)) {
    gl = std::move(state);
  }
};
// Raw handles are kept alive by the GrDirectContext (and SGGLState for GLES).
struct SGDeviceInfo {
  int32_t backend;
  const void *first, *second, *third;
};
struct SGContext : SGObject {
  sk_sp<GrDirectContext> context;
  SGDeviceInfo device = {};
};
struct SGTarget : SGObject {
  sk_sp<SkSurface> surface;
  sk_sp<GrDirectContext> context;
  SGDeviceInfo device = {};
  bool external = true;
  virtual bool prepareWrite() { return true; }
  virtual sk_sp<SkImage> snapshot() { return surface->makeImageSnapshot(); }
};
struct SGRecording {
  SkPictureRecorder recorder;
  bool independentTiles = true;
};
struct SGOpacityLayer {
  SkPictureRecorder recorder;
  SkCanvas *target;
  size_t depth;
  SkPaint paint;
};
// Immutable clip prefixes are shared by saved states, borrows and geometry.
struct SGClip {
  SkPath path;
  std::shared_ptr<const SGClip> previous;
  SkRect bounds;
  const bool rectangular;
  SGClip(SkPath value, std::shared_ptr<const SGClip> parent)
      : path(std::move(value)), previous(std::move(parent)),
        bounds(path.getBounds()),
        rectangular(!path.isInverseFillType() && path.isRect(nullptr) &&
                    (!previous || previous->rectangular)) {
    if (previous && !bounds.intersect(previous->bounds))
      bounds.setEmpty();
  }
};
struct SGCanvas : SGObject {
  sk_sp<SkSurface> surface;
  sk_sp<GrDirectContext> context;
  SGDeviceInfo device = {};
  std::shared_ptr<SGRecording> recording;
  SkCanvas *canvas;
  float scale;
  SkRect viewport;
  int base;
  std::vector<std::shared_ptr<const SGClip>> clips;
  std::vector<std::unique_ptr<SGOpacityLayer>> opacityLayers;
  SGCanvas(sk_sp<SkSurface> s, sk_sp<GrDirectContext> c, float dpi,
           std::shared_ptr<SGGLState> state = {}, void *nativeSurface = nullptr)
      : surface(std::move(s)), context(std::move(c)),
        canvas(surface->getCanvas()), scale(dpi),
        viewport(
            SkRect::MakeWH(surface->width() / dpi, surface->height() / dpi)),
        base(canvas->getSaveCount()), clips(1) {
    gl = std::move(state);
    glSurface = nativeSurface;
    canvas->save();
    canvas->scale(dpi, dpi);
  }
  explicit SGCanvas(const SGCanvas &parent)
      : surface(parent.surface), context(parent.context), device(parent.device),
        recording(parent.recording), canvas(parent.canvas), scale(parent.scale),
        viewport(parent.viewport), base(canvas->getSaveCount()),
        clips(1, parent.clips.back()) {
    gl = parent.gl;
    glSurface = parent.glSurface;
    canvas->save();
  }
  SGCanvas(sk_sp<SkSurface> s, sk_sp<GrDirectContext> c,
           std::shared_ptr<SGRecording> r, SkRect bounds,
           std::shared_ptr<SGGLState> state = {})
      : surface(std::move(s)), context(std::move(c)), recording(std::move(r)),
        canvas(recording->recorder.getRecordingCanvas()), scale(1),
        viewport(bounds), base(canvas->getSaveCount()), clips(1) {
    gl = std::move(state);
    canvas->save();
    canvas->clipRect(bounds);
  }
  ~SGCanvas() override;
  bool saveOpacityLayer(const SkPaint &paint);
  void restore();
  SkMatrix logical() const {
    return SkMatrix::Concat(SkMatrix::Scale(1 / scale, 1 / scale),
                            canvas->getLocalToDeviceAs3x3());
  }
};

inline bool sg_compatible(const SGCanvas *canvas,
                          const sk_sp<GrDirectContext> &context) {
  return !context || canvas->context == context;
}
struct SGGeometry : SGObject {
  SkMatrix matrix, inverse;
  bool invertible;
  bool rectangle;
  std::shared_ptr<const SGClip> clips;
  SkPath shape;
  SkRect viewport;
  bool visibilityKnown = false;
  SGBounds visible = {};
};

struct SGCapturedGeometry {
  SGGeometry *geometry;
  struct {
    float left, top, right, bottom;
  } hitBounds;
};

inline SkPoint sg_point(SGPoint p) { return {(float)p.x, (float)p.y}; }
inline SGPoint sg_point(SkPoint p) { return {p.x(), p.y()}; }
inline SkRect sg_rect(SGRect r) {
  return SkRect::MakeLTRB((float)r.x, (float)r.y, (float)(r.x + r.width),
                          (float)(r.y + r.height));
}
inline SGRect sg_rect(SkRect r) {
  return {r.x(), r.y(), static_cast<double>(r.right()) - r.left(),
          static_cast<double>(r.bottom()) - r.top()};
}
inline SkRRect sg_round_rect(SGRect rect, SGPoint topLeft, SGPoint topRight,
                             SGPoint bottomRight, SGPoint bottomLeft) {
  const SkVector radii[] = {sg_point(topLeft), sg_point(topRight),
                            sg_point(bottomRight), sg_point(bottomLeft)};
  SkRRect result;
  result.setRectRadii(sg_rect(rect), radii);
  return result;
}
inline SkColor4f sg_color(SGColor c) {
  return {(float)c.red, (float)c.green, (float)c.blue, (float)c.alpha};
}
inline SkMatrix sg_matrix(SGTransform m) {
  return SkMatrix::MakeAll((float)m.a, (float)m.c, (float)m.tx, (float)m.b,
                           (float)m.d, (float)m.ty, 0, 0, 1);
}
inline SkImageInfo sg_info(int width, int height,
                           SkAlphaType alpha = kPremul_SkAlphaType) {
  return SkImageInfo::Make(width, height, kRGBA_8888_SkColorType, alpha,
                           SkColorSpace::MakeSRGB());
}
