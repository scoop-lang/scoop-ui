#include "graphics.h"
#include "include/codec/SkCodecAnimation.h"
#include "include/codec/SkGifDecoder.h"
#include "include/core/SkBitmap.h"
#include <cstring>
#include <optional>

namespace {
// SkCodec treats a single image without a loop extension as infinite. Walk
// container blocks (skipping compressed subblocks) so absent and explicit
// infinite loops stay distinct, and an unfinished final record is not lost.
std::optional<int> gifRepetitions(const uint8_t *data, size_t size) {
  if (size < 13 || !SkGifDecoder::IsGif(data, size))
    return {};
  size_t at = 13;
  auto skip = [&](size_t n) {
    if (n > size - at)
      return false;
    at += n;
    return true;
  };
  auto palette = [&](uint8_t flags) {
    return !(flags & 0x80) || skip(3u << ((flags & 7) + 1));
  };
  if (!palette(data[10]))
    return {};
  int repeats = 0;
  while (at < size) {
    uint8_t type = data[at++];
    if (type == 0x3b)
      return repeats;
    if (type == 0)
      continue;
    if (type == 0x2c) {
      if (!skip(9) || !palette(data[at - 1]) || !skip(1))
        return {};
    } else if (type == 0x21) {
      if (!skip(1))
        return {};
      if (data[at - 1] == 0xff && size - at >= 16 && data[at] == 11 &&
          (!memcmp(data + at + 1, "NETSCAPE2.0", 11) ||
           !memcmp(data + at + 1, "ANIMEXTS1.0", 11)) &&
          data[at + 12] == 3 && data[at + 13] == 1) {
        int loops = data[at + 14] | data[at + 15] << 8;
        repeats = loops == 0 ? SkCodec::kRepetitionCountInfinite : loops;
      }
    } else
      return {};
    for (;;) {
      if (at == size)
        return {};
      uint8_t n = data[at++];
      if (n == 0)
        break;
      if (!skip(n))
        return {};
    }
  }
  return {};
}

struct Gif : SGObject {
  std::unique_ptr<SkCodec> codec;
  std::vector<SkCodec::FrameInfo> frames;
  int repeats;
  int previous = SkCodec::kNoFrame;
  SkBitmap pixels;

  // Walk dependencies iteratively when seeking backwards. Consecutive frames
  // normally need only the last eligible complete bitmap.
  sk_sp<SkImage> decode(int index) {
    if (index == previous)
      return SkImages::RasterFromBitmap(pixels);
    std::vector<int> chain;
    for (int i = index;;) {
      chain.push_back(i);
      int required = frames[i].fRequiredFrame;
      if (required == SkCodec::kNoFrame ||
          (previous >= required && previous < i))
        break;
      i = required;
    }
    auto info =
        sg_info(codec->dimensions().width(), codec->dimensions().height());
    SkBitmap decoded;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
      const int i = *it;
      if (!decoded.tryAllocPixels(info))
        return nullptr;
      SkCodec::Options options;
      options.fFrameIndex = i;
      if (frames[i].fRequiredFrame != SkCodec::kNoFrame) {
        if (!pixels.readPixels(decoded.pixmap()))
          return nullptr;
        options.fPriorFrame = previous;
      }
      if (codec->getPixels(info, decoded.getPixels(), decoded.rowBytes(),
                           &options) != SkCodec::kSuccess)
        return nullptr;
      decoded.setImmutable();
      if (frames[i].fDisposalMethod !=
          SkCodecAnimation::DisposalMethod::kRestorePrevious) {
        pixels = decoded;
        previous = i;
      }
    }
    return SkImages::RasterFromBitmap(decoded);
  }
};
} // namespace

extern "C" {
uint32_t scoop_graphics_image_id(SGImage *image) {
  return image->image->uniqueID();
}

Gif *scoop_graphics_gif_open(const uint8_t *bytes, int64_t length) {
  try {
    if (length < 1)
      return nullptr;
    const auto repeats = gifRepetitions(bytes, length);
    if (!repeats)
      return nullptr;
    auto gif = std::make_unique<Gif>();
    SkCodec::Result result;
    gif->codec =
        SkGifDecoder::Decode(SkData::MakeWithCopy(bytes, length), &result);
    if (!gif->codec || result != SkCodec::kSuccess)
      return nullptr;
    int count = gif->codec->getFrameCount();
    if (count < 1)
      return nullptr;
    gif->frames.resize(count);
    for (int i = 0; i < count; ++i) {
      if (!gif->codec->getFrameInfo(i, &gif->frames[i]) ||
          !gif->frames[i].fFullyReceived)
        return nullptr;
    }
    gif->repeats = *repeats;
    return gif.release();
  } catch (...) {
    return nullptr;
  }
}
int32_t scoop_graphics_gif_count(const Gif *gif) { return gif->frames.size(); }
int32_t scoop_graphics_gif_repeats(const Gif *gif) { return gif->repeats; }
int32_t scoop_graphics_gif_delay(const Gif *gif, int32_t index) {
  return gif->frames[index].fDuration;
}
SGImage *scoop_graphics_gif_frame(Gif *gif, int32_t index) {
  try {
    auto image = gif->decode(index);
    return image ? new SGImage(std::move(image)) : nullptr;
  } catch (...) {
    return nullptr;
  }
}
}
