#include "graphics.h"
#include "include/codec/SkCodec.h"
#include "include/codec/SkEncodedImageFormat.h"
#include "include/codec/SkJpegDecoder.h"
#include "include/codec/SkPixmapUtils.h"
#include "include/codec/SkPngDecoder.h"
#include "include/codec/SkWebpDecoder.h"
#include "include/core/SkData.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkPixmap.h"
#include "include/effects/SkGradient.h"
#include "include/encode/SkJpegEncoder.h"
#include "include/encode/SkPngEncoder.h"
#include "include/encode/SkWebpEncoder.h"
#include "include/gpu/ganesh/SkSurfaceGanesh.h"
#include <algorithm>
#include <cstring>

struct SGEncodedImage : SGObject {
  sk_sp<SkData> data;
  explicit SGEncodedImage(sk_sp<SkData> bytes) : data(std::move(bytes)) {}
};

extern "C" {
SGPaint *scoop_graphics_paint_create(SGColor color, int32_t style, double width,
                                     int32_t cap, int32_t join, double miter,
                                     bool aa) {
  try {
    auto result = std::make_unique<SGPaint>();
    result->paint.setColor4f(sg_color(color), SkColorSpace::MakeSRGB().get());
    result->paint.setStyle(style ? SkPaint::kStroke_Style
                                 : SkPaint::kFill_Style);
    result->paint.setStrokeWidth((float)width);
    result->paint.setStrokeCap((SkPaint::Cap)cap);
    result->paint.setStrokeJoin((SkPaint::Join)join);
    result->paint.setStrokeMiter((float)miter);
    result->paint.setAntiAlias(aa);
    return result.release();
  } catch (...) {
    return nullptr;
  }
}
int32_t scoop_graphics_paint_stop(SGPaint *value, double offset,
                                  SGColor color) {
  try {
    if (!value->positions.empty() && (float)offset <= value->positions.back())
      return -1;
    value->colors.push_back(sg_color(color));
    value->positions.push_back((float)offset);
    return 1;
  } catch (...) {
    return 0;
  }
}
int32_t scoop_graphics_paint_gradient(SGPaint *value, int32_t kind,
                                      SGPoint start, SGPoint end,
                                      double radius) {
  try {
    SkGradient gradient(SkGradient::Colors(value->colors, value->positions,
                                           SkTileMode::kClamp,
                                           SkColorSpace::MakeSRGB()),
                        {});
    SkPoint points[] = {sg_point(start), sg_point(end)};
    if ((kind == 0 && points[0] == points[1]) ||
        (kind == 1 && (float)radius <= 0))
      return -1;
    auto shader =
        kind == 0
            ? SkShaders::LinearGradient(points, gradient)
            : SkShaders::RadialGradient(points[0], (float)radius, gradient);
    if (!shader)
      return 0;
    value->paint.setShader(std::move(shader));
    return 1;
  } catch (...) {
    return 0;
  }
}
SGTarget *scoop_graphics_raster_create(int32_t width, int32_t height) {
  try {
    auto result = std::make_unique<SGTarget>();
    result->external = false;
    result->surface = SkSurfaces::Raster(sg_info(width, height));
    return result->surface ? result.release() : nullptr;
  } catch (...) {
    return nullptr;
  }
}
SGCanvas *scoop_graphics_target_canvas(SGTarget *target, double scale) {
  try {
    if (!target->prepareWrite())
      return nullptr;
    auto result =
        std::make_unique<SGCanvas>(target->surface, target->resources(),
                                   (float)scale, target->gl, target->glSurface);
    result->device = target->device;
    return result.release();
  } catch (...) {
    return nullptr;
  }
}
int32_t scoop_graphics_target_submit(SGTarget *target, bool wait) {
  try {
    if (!target->context)
      return 1;
    auto access = target->external
                      ? SkSurfaces::BackendSurfaceAccess::kPresent
                      : SkSurfaces::BackendSurfaceAccess::kNoAccess;
    GrFlushInfo info{};
#if !defined(__EMSCRIPTEN__)
    info = target->device.flushInfo();
#endif
    auto flushed = target->context->flush(target->surface.get(), access, info);
    return flushed.fSuccess &&
           target->context->submit(wait ? GrSyncCpu::kYes : GrSyncCpu::kNo);
  } catch (...) {
    return 0;
  }
}
int32_t scoop_graphics_target_read(SGTarget *target, uint8_t *bytes) {
  try {
    if (!scoop_graphics_target_submit(target, true))
      return 0;
    auto info = sg_info(target->surface->width(), target->surface->height(),
                        kUnpremul_SkAlphaType);
    bool read =
        target->surface->readPixels(info, bytes, info.minRowBytes(), 0, 0);
    return scoop_graphics_target_submit(target, true) && read;
  } catch (...) {
    return 0;
  }
}
SGImage *scoop_graphics_target_snapshot(SGTarget *target) {
  try {
#if defined(__EMSCRIPTEN__) && defined(SK_GRAPHITE)
    // Portable snapshots require synchronous readback, unavailable on WebGPU.
    if (target->graphite)
      return nullptr;
#endif
    auto result = target->surface->makeImageSnapshot();
    if (result && target->context) {
      if (!scoop_graphics_target_submit(target, true))
        return nullptr;
      result = result->makeRasterImage(target->context.get());
      if (!scoop_graphics_target_submit(target, true))
        return nullptr;
    }
    return result ? new SGImage(std::move(result)) : nullptr;
  } catch (...) {
    return nullptr;
  }
}
SGImage *scoop_graphics_image_pixels(int32_t width, int32_t height,
                                    const uint8_t *bytes, int64_t stride,
                                    bool bgra, bool premul, bool opaque) {
  try {
    if (width < 1 || height < 1 || stride < int64_t(width) * 4 ||
        uint64_t(stride) > SIZE_MAX || uint64_t(width) * 4 > SIZE_MAX ||
        uint64_t(height - 1) > (SIZE_MAX - uint64_t(width) * 4) / uint64_t(stride))
      return nullptr;
    const auto alpha = opaque ? kOpaque_SkAlphaType
                       : premul ? kPremul_SkAlphaType : kUnpremul_SkAlphaType;
    auto info = sg_info(width, height, alpha).makeColorType(
        bgra ? kBGRA_8888_SkColorType : kRGBA_8888_SkColorType);
    SkBitmap copy;
    if (!copy.tryAllocPixels(info))
      return nullptr;
    for (int y = 0; y < height; ++y) {
      auto *row = static_cast<uint8_t *>(copy.getAddr(0, y));
      std::memcpy(row, bytes + size_t(y) * size_t(stride), info.minRowBytes());
      if (opaque)
        for (size_t i = 3; i < info.minRowBytes(); i += 4)
          row[i] = 255;
    }
    copy.setImmutable();
    auto result = SkImages::RasterFromBitmap(copy);
    return result ? new SGImage(std::move(result)) : nullptr;
  } catch (...) {
    return nullptr;
  }
}
SGImage *scoop_graphics_image_rgba(int32_t width, int32_t height,
                                   const uint8_t *bytes) {
  try {
    auto info = sg_info(width, height, kUnpremul_SkAlphaType);
    auto result = SkImages::RasterFromPixmapCopy(
        SkPixmap(info, bytes, info.minRowBytes()));
    return result ? new SGImage(std::move(result)) : nullptr;
  } catch (...) {
    return nullptr;
  }
}
SGImage *scoop_graphics_image_decode(const uint8_t *bytes, int64_t count) {
  try {
    const SkCodecs::Decoder decoders[] = {SkPngDecoder::Decoder(),
                                          SkJpegDecoder::Decoder(),
                                          SkWebpDecoder::Decoder()};
    auto codec = SkCodec::MakeFromData(
        SkData::MakeWithCopy(bytes, (size_t)count), decoders);
    if (!codec || (codec->getEncodedFormat() == SkEncodedImageFormat::kWEBP &&
                   codec->isAnimated() != SkCodec::IsAnimated::kNo))
      return nullptr;
    auto info = codec->getInfo();
    if (info.alphaType() == kUnpremul_SkAlphaType)
      info = info.makeAlphaType(kPremul_SkAlphaType);
    SkBitmap pixels;
    // The lazy image generator also accepts incomplete/error-in-input results.
    // An owned decoded Image must instead finish all pixels successfully before
    // publishing them.
    if (!pixels.tryAllocPixels(info) ||
        codec->getPixels(pixels.pixmap()) != SkCodec::kSuccess)
      return nullptr;
    const auto origin = codec->getOrigin();
    if (origin != kTopLeft_SkEncodedOrigin) {
      if (SkEncodedOriginSwapsWidthHeight(origin))
        info = SkPixmapUtils::SwapWidthHeight(info);
      SkBitmap oriented;
      if (!oriented.tryAllocPixels(info) ||
          !SkPixmapUtils::Orient(oriented.pixmap(), pixels.pixmap(), origin))
        return nullptr;
      pixels = std::move(oriented);
    }
    pixels.setImmutable();
    auto result = SkImages::RasterFromBitmap(pixels);
    return result ? new SGImage(std::move(result)) : nullptr;
  } catch (...) {
    return nullptr;
  }
}
// Encoding is CPU-only. GPU targets expose synchronization through snapshot().
SGEncodedImage *scoop_graphics_image_encode(SGImage *source, int32_t format,
                                            int32_t quality, SGColor background) {
  try {
    SkPixmap pixels;
    if (source->context || !source->image->peekPixels(&pixels))
      return nullptr;
    sk_sp<SkData> data;
    switch (format) {
    case 0:
      data = SkPngEncoder::Encode(pixels, {});
      break;
    case 1: {
      SkJpegEncoder::Options options;
      options.fQuality = quality;
      if (pixels.isOpaque()) {
        data = SkJpegEncoder::Encode(pixels, options);
      } else {
        SkBitmap flattened;
        if (!flattened.tryAllocPixels(sg_info(pixels.width(), pixels.height(),
                                             kOpaque_SkAlphaType)))
          return nullptr;
        SkCanvas canvas(flattened);
        canvas.clear(sg_color(background));
        canvas.drawImage(source->image, 0, 0);
        data = SkJpegEncoder::Encode(flattened.pixmap(), options);
      }
      break;
    }
    case 2: {
      SkWebpEncoder::Options options;
      if (quality < 0)
        options.fCompression = SkWebpEncoder::Compression::kLossless;
      else
        options.fQuality = static_cast<float>(quality);
      data = SkWebpEncoder::Encode(pixels, options);
      break;
    }
    default:
      return nullptr;
    }
    if (!data || !data->size() || uint64_t(data->size()) > INT64_MAX)
      return nullptr;
    return new SGEncodedImage(std::move(data));
  } catch (...) {
    return nullptr;
  }
}
int64_t scoop_graphics_encoded_size(SGEncodedImage *image) {
  return static_cast<int64_t>(image->data->size());
}
int32_t scoop_graphics_encoded_copy(SGEncodedImage *image, uint8_t *dest,
                                    int64_t size) {
  if (!dest || size != scoop_graphics_encoded_size(image))
    return 0;
  std::memcpy(dest, image->data->data(), image->data->size());
  return 1;
}
int32_t scoop_graphics_image_dimension(SGImage *image, bool height) {
  return height ? image->image->height() : image->image->width();
}
int32_t scoop_graphics_canvas_clear(SGCanvas *value, SGColor color) {
  try {
    value->canvas->clear(sg_color(color));
    return 1;
  } catch (...) {
    return 0;
  }
}
int32_t scoop_graphics_canvas_shape(SGCanvas *value, int32_t kind, SGRect rect,
                                    SGPaint *paint) {
  try {
    switch (kind) {
    case 0:
      value->canvas->drawRect(sg_rect(rect), paint->paint);
      break;
    case 1:
      value->canvas->drawOval(sg_rect(rect), paint->paint);
      break;
    default:
      return -1;
    }
    return 1;
  } catch (...) {
    return 0;
  }
}
int32_t scoop_graphics_canvas_round_rect(SGCanvas *value, SGRect rect,
                                         SGPoint topLeft, SGPoint topRight,
                                         SGPoint bottomRight,
                                         SGPoint bottomLeft, SGPaint *paint) {
  try {
    value->canvas->drawRRect(
        sg_round_rect(rect, topLeft, topRight, bottomRight, bottomLeft),
        paint->paint);
    return 1;
  } catch (...) {
    return 0;
  }
}
int32_t scoop_graphics_canvas_line(SGCanvas *value, SGPoint start, SGPoint end,
                                   SGPaint *paint) {
  try {
    value->canvas->drawLine(sg_point(start), sg_point(end), paint->paint);
    return 1;
  } catch (...) {
    return 0;
  }
}
int32_t scoop_graphics_canvas_path(SGCanvas *value, SGPath *path,
                                   SGPaint *paint) {
  try {
    bool roundedRing = path->ring && value->context && !value->recording &&
                       paint->paint.getStyle() == SkPaint::kFill_Style;
    if (roundedRing && paint->paint.isAntiAlias()) {
      const auto &outer = path->ring->outer.getBounds();
      const auto &inner = path->ring->inner.getBounds();
      float inset = std::min(
          {inner.left() - outer.left(), inner.top() - outer.top(),
           outer.right() - inner.right(), outer.bottom() - inner.bottom()});
      // Independent edge masks exaggerate subpixel rings. Explicit pictures
      // also keep paths because their eventual device scale is not yet known.
      roundedRing =
          inset * value->canvas->getLocalToDeviceAs3x3().getMinScale() >= 1;
    }
    if (roundedRing)
      value->canvas->drawDRRect(path->ring->outer, path->ring->inner,
                                paint->paint);
    else
      value->canvas->drawPath(path->path, paint->paint);
    return 1;
  } catch (...) {
    return 0;
  }
}
int32_t scoop_graphics_canvas_image(SGCanvas *value, SGImage *image,
                                    SGRect rect, int32_t sampling,
                                    double opacity) {
  try {
    if (!sg_compatible(value, image->context))
      return -1;
    SkPaint paint;
    paint.setAlphaf((float)opacity);
    value->canvas->drawImageRect(
        image->image, sg_rect(rect),
        SkSamplingOptions(sampling ? SkFilterMode::kLinear
                                   : SkFilterMode::kNearest),
        &paint);
    return 1;
  } catch (...) {
    return 0;
  }
}
int32_t scoop_graphics_canvas_image_region(SGCanvas *value, SGImage *image,
                                           SGRect source, SGRect destination,
                                           int32_t sampling, double opacity,
                                           bool strict) {
  try {
    if (!sg_compatible(value, image->context))
      return -1;
    SkPaint paint;
    paint.setAlphaf((float)opacity);
    value->canvas->drawImageRect(
        image->image, sg_rect(source), sg_rect(destination),
        SkSamplingOptions(sampling ? SkFilterMode::kLinear
                                   : SkFilterMode::kNearest),
        &paint,
        strict ? SkCanvas::kStrict_SrcRectConstraint
               : SkCanvas::kFast_SrcRectConstraint);
    return 1;
  } catch (...) {
    return 0;
  }
}
bool scoop_graphics_image_compatible(SGCanvas *value, SGImage *image) {
  return sg_compatible(value, image->context);
}
}
