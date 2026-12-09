#include "graphics.h"
#include "include/pathops/SkPathOps.h"
#include <algorithm>
#include <limits>

static SGPoint queryPoint(const SkMatrix &matrix, SGPoint point) {
  if (matrix.hasPerspective())
    return sg_point(matrix.mapPoint(sg_point(point)));
  return {static_cast<double>(matrix.getScaleX()) * point.x +
              static_cast<double>(matrix.getSkewX()) * point.y +
              matrix.getTranslateX(),
          static_cast<double>(matrix.getSkewY()) * point.x +
              static_cast<double>(matrix.getScaleY()) * point.y +
              matrix.getTranslateY()};
}

static SGRect queryRect(const SkMatrix &matrix, SGRect rect) {
  const auto mapped = sg_rect(matrix.mapRect(sg_rect(rect)));
  if (matrix.hasPerspective() || (mapped.width != 0 && mapped.height != 0))
    return mapped;
  // Distant translations can round both native edges to the same scalar.
  // Keep the captured affine transform and recover extents before translating.
  const auto origin = queryPoint(matrix, {rect.x, rect.y});
  const double xx = static_cast<double>(matrix.getScaleX()) * rect.width;
  const double xy = static_cast<double>(matrix.getSkewX()) * rect.height;
  const double yx = static_cast<double>(matrix.getSkewY()) * rect.width;
  const double yy = static_cast<double>(matrix.getScaleY()) * rect.height;
  return {origin.x + std::min(0.0, xx) + std::min(0.0, xy),
          origin.y + std::min(0.0, yx) + std::min(0.0, yy),
          std::abs(xx) + std::abs(xy), std::abs(yx) + std::abs(yy)};
}

static int32_t clip(SGCanvas *value, const SkPath &path,
                    bool antiAlias = true) {
  try {
    auto transformed = path.tryMakeTransform(value->logical());
    if (!transformed)
      return -1;
    auto previous = value->clips.back();
    SkRect currentRect, previousRect;
    if (previous && transformed->isRect(&currentRect) &&
        previous->path.isRect(&previousRect)) {
      if (!currentRect.intersect(previousRect))
        currentRect.setEmpty();
      transformed = SkPathBuilder().addRect(currentRect).detach();
      previous = previous->previous;
    }
    auto next =
        std::make_shared<SGClip>(std::move(*transformed), std::move(previous));
    value->canvas->clipPath(path, antiAlias);
    value->clips.back() = std::move(next);
    return 1;
  } catch (...) {
    return 0;
  }
}
// Enclose points that Skia's float inverse transform can map into the local
// path bounds. Restrict each window axis using the other axis's entire range.
static void restrictAxis(float &lo, float &hi, double coefficient, double other,
                         double otherLo, double otherHi, double offset,
                         double localLo, double localHi) {
  if (coefficient == 0 || lo > hi)
    return;
  const double p = other * otherLo, q = other * otherHi;
  const double magnitude =
      std::abs(coefficient) *
          std::max(std::abs(double(lo)), std::abs(double(hi))) +
      std::max(std::abs(p), std::abs(q)) + std::abs(offset);
  if (magnitude >= std::numeric_limits<float>::max())
    return;
  // Covers both rounded products and additions (or fused operations), plus
  // subnormal results. Only reject when even that interval misses the path.
  const double error = 8 * (std::numeric_limits<float>::epsilon() * magnitude +
                            std::numeric_limits<float>::min());
  const double a = ((localLo - std::max(p, q)) - offset - error) / coefficient;
  const double b = ((localHi - std::min(p, q)) - offset + error) / coefficient;
  const double lower = std::min(a, b), upper = std::max(a, b);
  if (lower > hi || upper < lo) {
    lo = 1;
    hi = 0;
    return;
  }
  if (lower > lo)
    lo = std::nextafter(static_cast<float>(lower), -INFINITY);
  if (upper < hi)
    hi = std::nextafter(static_cast<float>(upper), INFINITY);
}

static SkRect windowHitBounds(const SGGeometry &value) {
  if (!value.invertible || value.viewport.isEmpty() ||
      (value.clips && value.clips->bounds.isEmpty()))
    return SkRect::MakeLTRB(1, 1, 0, 0);
  auto bounds = value.viewport;
  if (value.clips) {
    const auto &clip = value.clips->bounds;
    bounds = SkRect::MakeLTRB(std::max(bounds.left(), clip.left()),
                              std::max(bounds.top(), clip.top()),
                              std::min(bounds.right(), clip.right()),
                              std::min(bounds.bottom(), clip.bottom()));
  }
  const auto &m = value.inverse;
  const auto shape = value.shape.getBounds();
  if (m.hasPerspective() || value.shape.isInverseFillType() ||
      !shape.isFinite() || bounds.left() > bounds.right() ||
      bounds.top() > bounds.bottom())
    return bounds;
  // Translation is the common case. Expand the local edges before undoing
  // the float addition, including when a large translation cancels the point.
  if (m.isTranslate()) {
    const auto lower = [](float edge, float offset) {
      return std::nextafterf(std::nextafterf(edge, -INFINITY) - offset,
                             -INFINITY);
    };
    const auto upper = [](float edge, float offset) {
      return std::nextafterf(std::nextafterf(edge, INFINITY) - offset,
                             INFINITY);
    };
    return SkRect::MakeLTRB(
        std::max(bounds.left(), lower(shape.left(), m.getTranslateX())),
        std::max(bounds.top(), lower(shape.top(), m.getTranslateY())),
        std::min(bounds.right(), upper(shape.right(), m.getTranslateX())),
        std::min(bounds.bottom(), upper(shape.bottom(), m.getTranslateY())));
  }
  float l = bounds.left(), r = bounds.right(), t = bounds.top(),
        b = bounds.bottom();
  restrictAxis(l, r, m.getScaleX(), m.getSkewX(), t, b, m.getTranslateX(),
               shape.left(), shape.right());
  restrictAxis(l, r, m.getSkewY(), m.getScaleY(), t, b, m.getTranslateY(),
               shape.top(), shape.bottom());
  if (l <= r) {
    restrictAxis(t, b, m.getSkewX(), m.getScaleX(), l, r, m.getTranslateX(),
                 shape.left(), shape.right());
    restrictAxis(t, b, m.getScaleY(), m.getSkewY(), l, r, m.getTranslateY(),
                 shape.top(), shape.bottom());
  }
  return SkRect::MakeLTRB(l, t, r, b);
}

static SGCapturedGeometry geometry(SGCanvas *value, SkPath shape,
                                   bool rectangle) {
  try {
    auto result = std::make_unique<SGGeometry>();
    result->rectangle = rectangle;
    result->matrix = value->logical();
    result->invertible = result->matrix.invert(&result->inverse);
    result->clips = value->clips.back();
    result->shape = std::move(shape);
    result->viewport = value->viewport;
    const auto bounds = windowHitBounds(*result);
    return {result.release(),
            {bounds.left(), bounds.top(), bounds.right(), bounds.bottom()}};
  } catch (...) {
    return {};
  }
}

extern "C" {
SGTransform scoop_graphics_canvas_pixel_transform(SGCanvas *value) {
  const auto matrix = value->canvas->getLocalToDeviceAs3x3();
  return {matrix.getScaleX(), matrix.getSkewY(),      matrix.getSkewX(),
          matrix.getScaleY(), matrix.getTranslateX(), matrix.getTranslateY()};
}
SGBounds scoop_graphics_canvas_clip_bounds(SGCanvas *value) {
  SkRect result;
  if (!value->canvas->getLocalClipBounds(&result))
    return {};
  return {1, sg_rect(result)};
}
static bool blendMode(int32_t blend, SkBlendMode &mode) {
  switch (blend) {
  case 0:
    mode = SkBlendMode::kSrcOver;
    break;
  case 1:
    mode = SkBlendMode::kSrc;
    break;
  case 2:
    mode = SkBlendMode::kDstIn;
    break;
  case 3:
    mode = SkBlendMode::kPlus;
    break;
  case 4:
    mode = SkBlendMode::kDarken;
    break;
  case 5:
    mode = SkBlendMode::kLighten;
    break;
  default:
    return false;
  }
  return true;
}
int32_t scoop_graphics_paint_blend(SGCanvas *canvas, SGPaint *paint,
                                   int32_t blend) {
  SkBlendMode mode;
  if (!blendMode(blend, mode))
    return -1;
  paint->paint.setBlendMode(mode);
  if (canvas->recording && mode != SkBlendMode::kSrcOver)
    canvas->recording->independentTiles = false;
  return 1;
}
int32_t scoop_graphics_canvas_save(SGCanvas *value, double opacity, bool layer,
                                   SGFilter *filter, int32_t blend,
                                   bool hasBounds, SGRect bounds) {
  if (filter && !sg_compatible(value, filter->context))
    return -1;
  SkBlendMode mode;
  if (!blendMode(blend, mode))
    return -1;
  const size_t previousDepth = value->clips.size();
  try {
    value->clips.push_back(value->clips.back());
    if (layer) {
      SkPaint paint;
      paint.setAlphaf((float)opacity);
      paint.setBlendMode(mode);
      if (filter) {
        paint.setImageFilter(filter->filter);
        if (value->recording)
          value->recording->independentTiles = false;
      }
      if (!(opacity > 0 && opacity < 1 && !filter && !hasBounds &&
            mode == SkBlendMode::kSrcOver && value->saveOpacityLayer(paint))) {
        const SkRect sourceBounds = sg_rect(bounds);
        value->canvas->saveLayer(hasBounds ? &sourceBounds : nullptr, &paint);
      }
    } else {
      value->canvas->save();
    }
    return 1;
  } catch (...) {
    value->clips.resize(previousDepth);
    return 0;
  }
}
int32_t scoop_graphics_canvas_restore(SGCanvas *value) {
  if (value->clips.size() <= 1)
    return -1;
  value->restore();
  return 1;
}
int32_t scoop_graphics_canvas_concat(SGCanvas *value, SGTransform transform) {
  SkMatrix matrix = sg_matrix(transform);
  SkMatrix next =
      SkMatrix::Concat(value->canvas->getLocalToDeviceAs3x3(), matrix);
  if (!next.isFinite())
    return -1;
  value->canvas->concat(matrix);
  return 1;
}
int32_t scoop_graphics_canvas_clip_rect(SGCanvas *value, SGRect rect,
                                        bool antiAlias) {
  try {
    return clip(value, SkPathBuilder().addRect(sg_rect(rect)).detach(),
                antiAlias);
  } catch (...) {
    return 0;
  }
}
int32_t scoop_graphics_canvas_clip_path(SGCanvas *value, SGPath *path) {
  return clip(value, path->path);
}
SGCapturedGeometry scoop_graphics_geometry_rect(SGCanvas *value, SGRect rect) {
  try {
    return geometry(value, SkPathBuilder().addRect(sg_rect(rect)).detach(),
                    true);
  } catch (...) {
    return {};
  }
}
SGCapturedGeometry scoop_graphics_geometry_path(SGCanvas *value, SGPath *path) {
  return geometry(value, path->path, false);
}
static bool sameClips(const SGClip *x, const SGClip *y) {
  while (x != y) {
    if (!x || !y || x->path != y->path)
      return false;
    x = x->previous.get();
    y = y->previous.get();
  }
  return true;
}
int32_t scoop_graphics_geometry_same(const SGGeometry *a, const SGGeometry *b) {
  return a->matrix == b->matrix && a->viewport == b->viewport &&
         a->shape == b->shape && sameClips(a->clips.get(), b->clips.get());
}
int32_t scoop_graphics_geometry_matches_rect(const SGGeometry *geometry,
                                             SGCanvas *canvas, SGRect rect) {
  const auto next = sg_rect(rect);
  return geometry->rectangle && !next.isEmpty() &&
         geometry->shape.getBounds() == next &&
         geometry->viewport == canvas->viewport &&
         geometry->matrix == canvas->logical() &&
         sameClips(geometry->clips.get(), canvas->clips.back().get());
}
int32_t scoop_graphics_geometry_hit(const SGGeometry *value, SGPoint point) {
  if (!value->invertible || !std::isfinite(point.x) || !std::isfinite(point.y))
    return 0;
  SkPoint window = sg_point(point);
  if (!value->viewport.contains(window.x(), window.y()))
    return 0;
  if (value->clips) {
    const auto bounds = value->clips->bounds;
    if (bounds.isEmpty() || window.x() < bounds.left() ||
        window.x() > bounds.right() || window.y() < bounds.top() ||
        window.y() > bounds.bottom())
      return 0;
  }
  for (auto clip = value->clips.get(); clip; clip = clip->previous.get())
    if (!clip->path.contains(window))
      return 0;
  return value->shape.contains(value->inverse.mapPoint(window));
}
SGSample scoop_graphics_geometry_point(const SGGeometry *value, SGPoint point,
                                       bool inverse) {
  if (inverse && !value->invertible)
    return {};
  const auto result =
      queryPoint(inverse ? value->inverse : value->matrix, point);
  if (!std::isfinite(result.x) || !std::isfinite(result.y))
    return {};
  return {1, result, {0, 0}};
}
SGRect scoop_graphics_geometry_rect_map(const SGGeometry *value, SGRect rect) {
  return queryRect(value->matrix, rect);
}
SGRect scoop_graphics_geometry_bounds(SGGeometry *value) {
  return queryRect(value->matrix, sg_rect(value->shape.computeTightBounds()));
}
SGBounds scoop_graphics_geometry_visible(SGGeometry *value) {
  if (value->visibilityKnown)
    return value->visible;
  try {
    if (!value->invertible) {
      value->visibilityKnown = true;
      return {};
    }
    auto path = value->shape.tryMakeTransform(value->matrix);
    if (!path)
      return {-1, {}};
    SkRect bounds;
    if (!path->isInverseFillType()) {
      const auto conservative = path->getBounds();
      if (conservative.isFinite() &&
          (!SkRect::Intersects(conservative, value->viewport) ||
           (value->clips &&
            !SkRect::Intersects(conservative, value->clips->bounds)))) {
        value->visibilityKnown = true;
        return {};
      }
    }
    if (!path->isInverseFillType() && path->isRect(&bounds) &&
        (!value->clips || value->clips->rectangular)) {
      if (!bounds.intersect(value->viewport) ||
          (value->clips && !bounds.intersect(value->clips->bounds)))
        bounds.setEmpty();
      value->visible =
          bounds.isEmpty() ? SGBounds{} : SGBounds{1, sg_rect(bounds)};
      value->visibilityKnown = true;
      return value->visible;
    }
    for (auto clip = value->clips.get(); clip; clip = clip->previous.get()) {
      if (clip->rectangular) {
        path = Op(*path, SkPathBuilder().addRect(clip->bounds).detach(),
                  kIntersect_SkPathOp);
        if (!path)
          return {-1, {}};
        break;
      }
      path = Op(*path, clip->path, kIntersect_SkPathOp);
      if (!path)
        return {-1, {}};
    }
    path = Op(*path, SkPathBuilder().addRect(value->viewport).detach(),
              kIntersect_SkPathOp);
    if (!path)
      return {-1, {}};
    bounds = path->computeTightBounds();
    if (!bounds.isFinite())
      return {-1, {}};
    value->visible =
        bounds.isEmpty() ? SGBounds{} : SGBounds{1, sg_rect(bounds)};
    value->visibilityKnown = true;
    return value->visible;
  } catch (...) {
    return {-1, {}};
  }
}
}
