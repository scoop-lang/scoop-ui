#include "font_catalog.h"
#include "include/core/SkTextBlob.h"
#include <cstring>

namespace {
using Info = sgt::Paragraph::VisitorInfo;
struct Glyph {
  STPoint position;
  STRange range;
  int32_t id;
};
struct Axis {
  std::string tag;
  double value;
};
struct Run {
  int64_t line, font;
  double size;
  bool ltr;
  std::string family, postscript, synthetic;
  std::vector<Axis> axes;
  std::vector<Glyph> glyphs;
};
struct Runs final : STObject {
  std::vector<Run> values;
};
struct RunInfo {
  int64_t line, font, axes, glyphs;
  double size;
  STFontString family, postscript, synthetic;
  int32_t ltr;
};
struct AxisInfo {
  STFontString tag;
  double value;
};

void describe(STTextLayout &layout, const SkFont &font, Run &out) {
  auto &fonts = layout.run_fonts;
  auto found = std::find(fonts.begin(), fonts.end(), font);
  out.font = found - fonts.begin();
  if (found == fonts.end())
    fonts.push_back(font);
  out.size = font.getSize();
  auto *face = font.getTypeface();
  if (!face)
    return;
  SkString family, postscript;
  face->getFamilyName(&family);
  out.family.assign(family.c_str(), family.size());
  if (face->getPostScriptName(&postscript))
    out.postscript.assign(postscript.c_str(), postscript.size());
  int count = face->getVariationDesignPosition({});
  if (count <= 0)
    return;
  std::vector<SkFontArguments::VariationPosition::Coordinate> axes(count);
  if (face->getVariationDesignPosition({axes.data(), axes.size()}) != count)
    throw std::runtime_error("font coordinates unavailable");
  for (const auto &axis : axes) {
    char tag[4];
    hb_tag_to_string(axis.axis, tag);
    out.axes.push_back({std::string(tag, 4), axis.value});
  }
}

// Only contiguous displayed clusters may travel with a blob. A gap can contain
// invisible text, an inline object or content from another line.
sk_sp<SkTextBlob> source_blob(const Info &info, const uint32_t *ends,
                              const char *text, size_t length) {
  if (info.count <= 0)
    throw std::runtime_error("missing text run");
  uint32_t first = info.utf8Starts[0], last = ends[0];
  for (int i = 0; i < info.count; ++i) {
    const auto start = info.utf8Starts[i], end = ends[i];
    if (start >= end || end > length || start > last || end < first ||
        (text[start] & 0xc0) == 0x80 ||
        (end < length && (text[end] & 0xc0) == 0x80))
      throw std::runtime_error("unmapped text cluster");
    first = std::min(first, start);
    last = std::max(last, end);
  }
  if (last - first > INT_MAX)
    throw std::runtime_error("text run too long");
  SkTextBlobBuilder builder;
  const auto &buffer = builder.allocRunTextPos(info.font, info.count, last - first);
  std::memcpy(buffer.utf8text, text + first, last - first);
  for (int i = 0; i < info.count; ++i) {
    buffer.glyphs[i] = info.glyphs[i];
    buffer.points()[i] = info.positions[i];
    buffer.clusters[i] = info.utf8Starts[i] - first;
  }
  auto result = builder.make();
  if (!result)
    throw std::runtime_error("text blob creation failed");
  return result;
}
} // namespace

extern "C" {
Runs *scoop_graphics_text_runs(STTextLayout *layout, int64_t first, int64_t end) {
  try {
    const std::lock_guard<std::recursive_mutex> guard(layout->data->mutex);
    auto result = std::make_unique<Runs>();
    layout->paragraph->visitLineRuns(first, end,
        [&](size_t line, const Info &info, const uint32_t *ends, bool ltr,
            const SkString &synthetic) {
          auto &run = result->values.emplace_back();
          run.line = line;
          run.ltr = ltr;
          run.synthetic.assign(synthetic.c_str(), synthetic.size());
          describe(*layout, info.font, run);
          for (int i = 0; i < info.count; ++i) {
            const auto point = info.origin + info.positions[i];
            STRange range{info.utf8Starts[i], ends[i]};
            if (!synthetic.isEmpty() || range.start >= range.end ||
                !layout->data->scalar(range.start) || !layout->data->scalar(range.end))
              range = {-1, -1};
            run.glyphs.push_back({{point.x(), point.y()}, range, info.glyphs[i]});
          }
        });
    return result.release();
  } catch (...) {
    return nullptr;
  }
}
int64_t scoop_graphics_text_runs_count(Runs *runs) {
  return runs->values.size();
}
RunInfo scoop_graphics_text_run_info(Runs *runs, int64_t index) {
  const auto &v = runs->values[index];
  return {v.line, v.font, (int64_t)v.axes.size(), (int64_t)v.glyphs.size(),
          v.size, st_font_string(v.family), st_font_string(v.postscript),
          st_font_string(v.synthetic), v.ltr ? 1 : 0};
}
AxisInfo scoop_graphics_text_run_axis(Runs *runs, int64_t index, int64_t axis) {
  const auto &v = runs->values[index].axes[axis];
  return {st_font_string(v.tag), v.value};
}
Glyph scoop_graphics_text_run_glyph(Runs *runs, int64_t index, int64_t glyph) {
  return runs->values[index].glyphs[glyph];
}

int32_t scoop_graphics_text_paint_lines(STTextLayout *layout, SkCanvas *canvas,
                                        STPoint origin, int64_t first,
                                        int64_t end, bool source) {
  try {
    const std::lock_guard<std::recursive_mutex> guard(layout->data->mutex);
    std::vector<sk_sp<SkTextBlob>> blobs;
    sgt::Paragraph::BlobTransform transform;
    size_t next = 0;
    if (source) {
      // This SkParagraph revision builds one positioned run per non-null
      // foreground blob. Prepare all replacements before touching the canvas.
      layout->paragraph->visitLineRuns(first, end,
          [&](size_t, const Info &info, const uint32_t *ends, bool,
              const SkString &synthetic) {
            const auto &text = layout->data->text;
            blobs.push_back(synthetic.isEmpty()
                ? source_blob(info, ends, text.data(), text.size())
                : source_blob(info, ends, synthetic.c_str(), synthetic.size()));
          });
      transform = [&](const sk_sp<SkTextBlob> &) { return blobs.at(next++); };
    }
    layout->paragraph->paintLines(canvas, origin.x, origin.y, first, end, transform);
    return next == blobs.size() ? 1 : 0;
  } catch (...) {
    return 0;
  }
}
}
