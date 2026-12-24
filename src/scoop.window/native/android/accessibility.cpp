#include "../accessibility/core.h"
#include "window.h"
#include <cerrno>
#include <cmath>
#include <unistd.h>

namespace android_scene {
namespace {
// Publications can originate outside the JNI method that initially bound the
// scene. Keep the local references bounded by one node even in a large tree.
struct LocalFrame {
  JNIEnv *env;
  explicit LocalFrame(JNIEnv *env) : env(env) {}
  ~LocalFrame() { env->PopLocalFrame(nullptr); }
};

bool project(const Window &window, const swax::State &state) {
  const auto &d = state.data;
  if (!d.number)
    return true;
  auto *env = window.env;
  if (env->PushLocalFrame(12) < 0) {
    window.clearException();
    return false;
  }
  LocalFrame frame(env);
  const bool selection =
      swax::publicText(state) && d.anchor >= 0 && d.cursor >= 0;
  // Matched by ScoopAccessibility.Node. Text never crosses the JNI modified
  // UTF-8 boundary, including embedded NULs and supplementary code points.
  const jlong values[] = {
      d.number,
      d.parent,
      d.order,
      static_cast<jlong>(d.content_revision),
      d.role,
      d.flags,
      d.actions,
      d.checked,
      d.selected,
      d.expanded,
      d.live,
      selection ? swax::textUnits(*state.text[3], d.anchor, true) : -1,
      selection ? swax::textUnits(*state.text[3], d.cursor, true) : -1,
      d.table_rows,
      d.table_columns,
      d.cell_row,
      d.cell_column,
      d.row_span,
      d.column_span,
      state.count,
      state.selectionKind,
      d.has_range,
      d.visible,
      d.scroll_orientation};
  const jdouble geometry[] = {d.visible_x,      d.visible_y, d.visible_width,
                              d.visible_height, d.minimum,   d.maximum,
                              d.number_value};
  auto numbers = env->NewLongArray(std::size(values));
  if (window.clearException() || !numbers)
    return false;
  env->SetLongArrayRegion(numbers, 0, std::size(values), values);
  if (window.clearException())
    return false;
  auto bounds = env->NewDoubleArray(std::size(geometry));
  if (window.clearException() || !bounds)
    return false;
  env->SetDoubleArrayRegion(bounds, 0, std::size(geometry), geometry);
  if (window.clearException())
    return false;
  jbyteArray fields[5] = {};
  for (size_t i = 0; i < std::size(fields); ++i) {
    if (!state.text[i] || (i == 3 && (d.flags & SWAXProtected)))
      continue;
    const auto &text = *state.text[i];
    fields[i] = window.bytes(reinterpret_cast<const uint8_t *>(text.data()),
                             text.size());
    if (!fields[i])
      return false;
  }
  return window.invoke("accessibilityNode", "([J[D[B[B[B[B[B)V", numbers,
                       bounds, fields[0], fields[1], fields[2], fields[3],
                       fields[4]);
}
} // namespace

struct Accessible final : swax::Host {
  explicit Accessible(Window *owner) : window(owner) {}
  Window *window;
  std::weak_ptr<swax::Tree> tree;
  bool synchronized = false;

  bool onOwner() const override { return gettid() == getpid(); }
  int32_t dispatch(const std::function<int32_t()> &body) override {
    return window && onOwner() ? body() : 4;
  }
  bool enabled() const override {
    return window && window->foreground && window->view;
  }
  bool visible() const override {
    return enabled() && window->snapshot().visible;
  }
  bool focused() const override { return visible() && window->focused; }
  swax::Rect bounds() const override {
    if (!window)
      return {};
    auto view = window->snapshot();
    return {0, 0, view.width, view.height};
  }
  std::optional<swax::Point> origin() const {
    if (!window || !window->view || !onOwner())
      return {};
    auto *env = window->env;
    auto location = env->NewIntArray(2);
    if (window->clearException() || !location)
      return {};
    jint xy[2];
    bool ok = window->invoke("getLocationOnScreen", "([I)V", location);
    if (ok)
      env->GetIntArrayRegion(location, 0, 2, xy);
    env->DeleteLocalRef(location);
    if (!ok || window->clearException())
      return {};
    return swax::Point{double(xy[0]), double(xy[1])};
  }
  std::optional<swax::Rect> toScreen(swax::Rect value) const override {
    auto base = origin();
    if (!base)
      return {};
    double scale = window->scale;
    return swax::Rect{base->x + value.x * scale, base->y + value.y * scale,
                      value.width * scale, value.height * scale};
  }
  std::optional<swax::Point> fromScreen(swax::Point point) const override {
    auto base = origin();
    if (!base)
      return {};
    return swax::Point{(point.x - base->x) / window->scale,
                       (point.y - base->y) / window->scale};
  }
  bool publish(const swax::Snapshot &snapshot,
               const swax::Change *updates = nullptr) {
    const bool reset = !updates || !synchronized;
    synchronized = false;
    if (!window || !window->view)
      return false;
    auto begin = window->method("accessibilityBegin", "(Z)Z");
    if (!begin)
      return false;
    bool active = window->env->CallBooleanMethod(window->view, begin,
                                                 static_cast<jboolean>(reset));
    if (window->clearException() || !active)
      return false;
    if (reset) {
      for (const auto &[number, state] : snapshot.nodes)
        if (!project(*window, *state))
          return false;
    } else {
      for (auto number : updates->removed)
        if (!window->invoke("accessibilityRemoved", "(J)V",
                            static_cast<jlong>(number)))
          return false;
      for (auto number : updates->changed)
        if (!project(*window, *snapshot.nodes.at(number)))
          return false;
    }
    synchronized = window->invoke(
        "accessibilityCommit", "(JZ)V", static_cast<jlong>(snapshot.focused),
        static_cast<jboolean>(reset || updates->structure));
    return synchronized;
  }
  void changed(const swax::Change &change) override {
    publish(*change.after, &change);
  }
  void announce(int64_t node, const std::string &text,
                int32_t priority) override {
    if (!window || !window->view)
      return;
    auto data = window->bytes(reinterpret_cast<const uint8_t *>(text.data()),
                              text.size());
    if (data) {
      window->invoke("accessibilityAnnounce", "(J[BI)V",
                     static_cast<jlong>(node), data, priority);
      window->env->DeleteLocalRef(data);
    }
  }
  void close() override {
    if (window) {
      if (window->view)
        window->invoke("accessibilityReset", "()V");
      window->accessible.reset();
      window = nullptr;
    }
  }
};

bool Window::accessibleAction(const Input &input) {
  auto host = accessible.lock();
  auto tree = host ? host->tree.lock() : nullptr;
  auto snapshot = tree ? tree->snapshot() : nullptr;
  if (!snapshot)
    return false;
  if (input.a == -1)
    return host->publish(*snapshot);
  if (input.a == -2) {
    // Use only mounted geometry, never the virtual collection callback.
    for (auto n : snapshot->hitOrder) {
      auto state = tree->state(n);
      if (state && state->hit && state->data.visible && tree->exposed(n) &&
          state->hit->data.contains(state->hit->data.context, input.x / scale,
                                    input.y / scale))
        return invoke("accessibilityHover", "(J)V", static_cast<jlong>(n));
    }
    return invoke("accessibilityHover", "(J)V", jlong(0));
  }
  int64_t number =
      (static_cast<int64_t>(input.c) << 32) | static_cast<uint32_t>(input.b);
  auto state = tree->state(number);
  if (!state || !number || (state->data.flags & SWAXIgnored))
    return false;
  if (input.a == 2) {
    if (!input.payload || (state->data.flags & SWAXReadOnly))
      return false;
    auto array = static_cast<jbyteArray>(input.payload);
    auto length = env->GetArrayLength(array);
    std::string text(length, '\0');
    if (length)
      env->GetByteArrayRegion(array, 0, length,
                              reinterpret_cast<jbyte *>(text.data()));
    return !clearException() && tree->perform(number, 2, text) == 1;
  }
  if (input.a == 5) {
    if (!input.payload || !swax::publicText(*state))
      return false;
    auto selection = static_cast<jlongArray>(input.payload);
    if (env->GetArrayLength(selection) != 3)
      return false;
    jlong args[3];
    env->GetLongArrayRegion(selection, 0, 3, args);
    if (clearException() ||
        static_cast<uint64_t>(args[0]) != state->data.content_revision)
      return false;
    auto start = swax::utf8Offset(*state->text[3], args[1], true);
    auto end = swax::utf8Offset(*state->text[3], args[2], true);
    return start >= 0 && end >= 0 &&
           tree->perform(number, 5, {}, start, end,
                         state->data.content_revision) == 1;
  }
  return tree->perform(number, input.a, {}, -1, -1, 0, input.x) == 1;
}
} // namespace android_scene

extern "C" {
struct AndroidAccessibilityCreated {
  void *pointer;
  int64_t error;
};
AndroidAccessibilityCreated scoop_window_accessibility_create(
    void *pointer, SWAccessibilityCallback callback, void *context) {
  auto *window = static_cast<android_scene::Window *>(pointer);
  if (!window || !callback || gettid() != getpid() ||
      !window->accessible.expired())
    return {nullptr, -4};
  try {
    auto host = std::make_shared<android_scene::Accessible>(window);
    auto handle = std::make_unique<swax::Handle>();
    handle->tree = std::make_shared<swax::Tree>(host, callback, context);
    host->tree = handle->tree;
    window->accessible = host;
    return {handle.release(), 0};
  } catch (const std::bad_alloc &) {
    return {nullptr, ENOMEM};
  } catch (...) {
    return {nullptr, 1};
  }
}
}
