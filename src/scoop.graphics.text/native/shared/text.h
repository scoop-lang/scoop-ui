#pragma once

#include "include/core/SkCanvas.h"
#include "include/core/SkData.h"
#include "include/core/SkFontArguments.h"
#include "include/core/SkTypeface.h"
#include "modules/skparagraph/include/ParagraphBuilder.h"
#include "modules/skparagraph/include/TypefaceFontProvider.h"
#include "modules/skunicode/include/SkUnicode.h"
#include "src/core/SkUTF.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace sgt = skia::textlayout;

struct STPoint {
  double x, y;
};
struct STRect {
  double x, y, width, height;
};
struct STColor {
  double red, green, blue, alpha;
};
struct STObject {
  virtual ~STObject() = default;
  virtual void release() { delete this; }
};
inline SkColor4f st_color(STColor value) {
  return {(float)value.red, (float)value.green, (float)value.blue,
          (float)value.alpha};
}
inline STRect st_rect(const SkRect &value) {
  return {value.x(), value.y(), value.width(), value.height()};
}

sk_sp<SkFontMgr> st_system_fonts();
std::vector<sk_sp<SkTypeface>> st_data_faces(const sk_sp<SkFontMgr> &system,
                                             const sk_sp<SkData> &data,
                                             int first, int count);
SkString st_system_family(int category);

struct STFontEntry {
  sk_sp<SkTypeface> face;
  SkString family;
};
struct STFonts : STObject {
  sk_sp<SkFontMgr> system;
  std::vector<STFontEntry> entries;
  std::vector<STFontEntry> system_aliases;
  bool fallback;
  STFonts(sk_sp<SkFontMgr> manager, bool enabled);
};
struct STTextStyleData {
  STColor color;
  double size, height, letter, word;
  int32_t weight, width, slant, has_height;
};
struct STTextStyle : STObject {
  sgt::TextStyle style;
  std::vector<SkString> families;
  std::vector<SkFontArguments::VariationPosition::Coordinate> variations;
};
struct STRichRun {
  std::string text;
  sgt::TextStyle style;
  bool placeholder = false;
};
struct STRange {
  int64_t start, end;
};
struct STWord {
  STRange range;
  bool whitespace;
};
struct STParagraphBuilder : STObject {
  sk_sp<sgt::FontCollection> fonts;
  sgt::ParagraphStyle style;
  std::string text;
  std::vector<STRichRun> runs;
  std::vector<STRange> inlines;
  explicit STParagraphBuilder(const STFonts &source);
  sgt::TextStyle resolve(sgt::TextStyle value) const;

private:
  std::unordered_map<std::string, sk_sp<SkFontStyleSet>> multi_face_families;
};
struct STTextData {
  std::recursive_mutex mutex;
  std::string text;
  sk_sp<SkUnicode> unicode;
  std::vector<size_t> to16, to8;
  std::vector<int64_t> graphemes;
  std::vector<STRange> inlines;
  std::string locale;
  bool words_known = false;
  std::vector<STWord> words;
  STTextData(std::string value, std::vector<STRange> objects,
             std::string language);
  void find_words();
  const STWord *word_at(int64_t byte, int32_t affinity);
  bool hard_break(int64_t start, int64_t end) const {
    const char *cursor = text.data() + start;
    const char *limit = text.data() + end;
    while (cursor < limit)
      if (unicode->isHardBreak(SkUTF::NextUTF8(&cursor, limit)))
        return true;
    return false;
  }
  bool scalar(int64_t index) const {
    return index >= 0 && (size_t)index < to16.size() &&
           to16[index] != std::numeric_limits<size_t>::max();
  }
  bool grapheme(int64_t index) const {
    return std::binary_search(graphemes.begin(), graphemes.end(), index);
  }
  size_t byte(size_t utf16) const { return to8.at(utf16); }
};
struct STParagraph : STObject {
  sk_sp<sgt::FontCollection> fonts;
  sgt::ParagraphStyle style;
  std::vector<STRichRun> runs;
  std::shared_ptr<STTextData> data;
  explicit STParagraph(const STParagraphBuilder &builder)
      : fonts(builder.fonts), style(builder.style), runs(builder.runs),
        data(std::make_shared<STTextData>(
            builder.text, builder.inlines,
            builder.style.getTextStyle().getLocale().c_str())) {}
};
struct STTextLine {
  STRange range, content, visible;
  STRect rect;
  double baseline, ascent, descent;
  int32_t hard_break;
};
struct STLayoutInfo {
  double width, height, minimum, maximum, alphabetic, ideographic;
  int64_t lines, graphemes;
  int32_t exceeded, unresolved;
};
struct STTextHit {
  int64_t byte;
  int32_t affinity, status;
};
struct STCaret {
  STRect rect;
  int32_t status;
};
struct STRangeQuery {
  STRange range;
  int32_t status;
};
struct STCaretMove {
  int64_t byte;
  double preferred_x;
  int32_t affinity, status;
};
struct STTextBox {
  STRect rect;
  int32_t direction;
};
struct STTextBoxes : STObject {
  std::vector<sgt::TextBox> values;
};
struct STSelection {
  void *pointer;
  int32_t status;
};
struct STInlineMetrics {
  double width, height, offset;
  int32_t alignment, baseline;
};
struct STInlineBox {
  STRect rect;
  int64_t line;
  int32_t direction, visible;
};
struct STVisualCaret {
  int64_t byte;
  int32_t affinity;
  double x;
  bool right_edge;
};
struct STTextLayout : STObject {
  std::atomic<uint64_t> references{1};
  std::unique_ptr<sgt::Paragraph> paragraph;
  std::shared_ptr<STTextData> data;
  sgt::ParagraphStyle style;
  std::vector<STTextLine> lines;
  std::vector<SkFont> run_fonts;
  std::vector<size_t> line_ends;
  std::vector<STInlineBox> inlines;
  STLayoutInfo info;
  bool paint_bounds_known = false;
  SkRect paint_bounds = SkRect::MakeEmpty();
  bool carets_known = false;
  std::vector<std::vector<STVisualCaret>> carets;
  STTextLayout(const STParagraph &source, double width, bool wrap,
               const STInlineMetrics *metrics, size_t count);
  void retain() { references.fetch_add(1, std::memory_order_relaxed); }
  void release() override {
    if (references.fetch_sub(1, std::memory_order_acq_rel) == 1)
      delete this;
  }
  void place_inlines();
  void find_carets();
  size_t visible_end() const;
  int line_at(size_t byte, bool upstream) const;
};

extern "C" STCaret scoop_graphics_text_caret(void *pointer, int64_t byte,
                                             int32_t affinity,
                                             double thickness);
extern "C" STTextHit scoop_graphics_text_hit(void *pointer, STPoint point);
extern "C" STSelection
scoop_graphics_text_selection(void *pointer, int64_t start, int64_t end);
extern "C" STRangeQuery
scoop_graphics_text_word_range(void *pointer, int64_t byte, int32_t affinity);
extern "C" STRangeQuery
scoop_graphics_text_logical_line(void *pointer, int64_t byte, int32_t affinity);
