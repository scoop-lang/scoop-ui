#include "text_semantics.h"
#include <memory>

// Incoming arrays are borrowed only by the factory. All system queries below
// operate on immutable native values, including when called off the UI thread.
namespace {
struct Line {
  UITextLine range;
  int32_t hard;
};
struct Fragment {
  UITextRange range;
  int64_t line;
  UITextPoint quad[4];
  int32_t direction;
};
struct Caret {
  int64_t byte;
  int32_t affinity;
  UITextRect bounds;
};
struct Snapshot {
  std::atomic<uint64_t> refs{1};
  std::vector<int64_t> graphemes, words;
  std::vector<Line> lines;
  std::vector<Fragment> fragments;
  // Running maximum handles multiple outlines and partly overlapping clusters.
  std::vector<int64_t> prefix_end;
  std::vector<Caret> carets;
};
void retain(void *context) {
  static_cast<Snapshot *>(context)->refs.fetch_add(1, std::memory_order_relaxed);
}
void release(void *context) {
  auto *value = static_cast<Snapshot *>(context);
  if (value->refs.fetch_sub(1, std::memory_order_acq_rel) == 1)
    delete value;
}

bool contains(const Fragment &item, UITextPoint point) {
  bool inside = false;
  for (int i = 0; i < 4; ++i) {
    auto a = item.quad[i], b = item.quad[(i + 1) % 4];
    if ((a.y > point.y) != (b.y > point.y) &&
        point.x < a.x + (b.x - a.x) * (point.y - a.y) / (b.y - a.y))
      inside = !inside;
  }
  return inside;
}
UITextPosition hit(void *context, UITextPoint point) {
  const auto &v = *static_cast<Snapshot *>(context);
  for (const auto &fragment : v.fragments)
    if (contains(fragment, point))
      return {fragment.range.start, 1, 1};
  return {0, 0, 0};
}
UITextCaret caret(void *context, int64_t byte, int32_t affinity, double) {
  for (const auto &item : static_cast<Snapshot *>(context)->carets)
    if (item.byte == byte && item.affinity == affinity)
      return {item.bounds, 1};
  return {{}, 0};
}
int32_t boxes(void *context, int64_t start, int64_t end, void *target,
              UITextBoxVisitor visitor) {
  const auto &v = *static_cast<Snapshot *>(context);
  const auto first = std::upper_bound(v.prefix_end.begin(), v.prefix_end.end(), start);
  for (size_t i = first - v.prefix_end.begin(); i < v.fragments.size(); ++i) {
    const auto &item = v.fragments[i];
    if (item.range.start >= end)
      break;
    if (item.range.end <= start)
      continue;
    double l = item.quad[0].x, r = l, t = item.quad[0].y, b = t;
    for (auto p : item.quad) {
      l = std::min(l, p.x);
      r = std::max(r, p.x);
      t = std::min(t, p.y);
      b = std::max(b, p.y);
    }
    visitor(target, {l, t, r - l, b - t}, item.direction);
  }
  return 1;
}
int64_t line_index(void *context, int64_t byte, int32_t affinity) {
  const auto &v = *static_cast<Snapshot *>(context);
  if (v.lines.empty() || byte < 0 || byte > v.graphemes.back())
    return -1;
  const auto probe = byte > 0 && !affinity ? byte - 1 : byte;
  auto next = std::upper_bound(v.lines.begin(), v.lines.end(), probe,
      [](int64_t offset, const Line &line) { return offset < line.range.start; });
  return next - v.lines.begin() - 1;
}
UITextRangeResult line_range(void *context, int64_t index) {
  const auto &v = *static_cast<Snapshot *>(context);
  if (index < 0 || (size_t)index >= v.lines.size())
    return {{}, -1};
  auto line = v.lines[index].range;
  return {{line.start, line.end}, 1};
}
UITextRangeResult range(void *context, int64_t byte, int32_t affinity, int32_t unit) {
  const auto &v = *static_cast<Snapshot *>(context);
  if (byte < 0 || byte > v.graphemes.back())
    return {{}, -1};
  if (unit < 2) {
    const auto &offsets = unit == 0 ? v.graphemes : v.words;
    auto next = std::upper_bound(offsets.begin(), offsets.end(), byte);
    if (byte > 0 && !affinity && next[-1] == byte)
      --next;
    if (next == offsets.end())
      return {{byte, byte}, 1};
    return {{next[-1], *next}, 1};
  }
  auto index = line_index(context, byte, affinity);
  if (index < 0)
    return {{}, 0};
  if (unit == 2)
    return line_range(context, index);
  size_t first = index, last = index;
  while (first && !v.lines[first - 1].hard)
    --first;
  while (last + 1 < v.lines.size() && !v.lines[last].hard)
    ++last;
  return {{v.lines[first].range.start, v.lines[last].range.end}, 1};
}
} // namespace

extern "C" UITextSource *scoop_ui_read_only_text(
    const int64_t *graphemes, int64_t count, const int64_t *words, int64_t word_count,
    const Line *lines, int64_t line_count, const Fragment *fragments,
    int64_t fragment_count, const Caret *carets, int64_t caret_count) {
  try {
    if (count < 1 || word_count < 1 || graphemes[0] || words[0])
      return nullptr;
    auto v = std::make_unique<Snapshot>();
    v->graphemes.assign(graphemes, graphemes + count);
    v->words.assign(words, words + word_count);
    if (line_count)
      v->lines.assign(lines, lines + line_count);
    if (fragment_count)
      v->fragments.assign(fragments, fragments + fragment_count);
    if (caret_count)
      v->carets.assign(carets, carets + caret_count);
    std::stable_sort(v->fragments.begin(), v->fragments.end(),
        [](const Fragment &a, const Fragment &b) { return a.range.start < b.range.start; });
    int64_t last = 0;
    for (const auto &fragment : v->fragments) {
      last = std::max(last, fragment.range.end);
      v->prefix_end.push_back(last);
    }
    std::vector<UITextLine> rows;
    for (const auto &line : v->lines)
      rows.push_back(line.range);
    UITextLayout layout{v.get(), retain, release, hit, caret, boxes, range,
                        line_range, line_index};
    const auto length = v->graphemes.back();
    UITextSourceData data{length, length, 0, 0, 1, 0, graphemes, count, nullptr,
                          0, rows.data(), line_count, nullptr, 0};
    auto *source = new UITextSource(layout, data);
    release(v.release());
    return source;
  } catch (...) {
    return nullptr;
  }
}
