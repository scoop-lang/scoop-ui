#include "text.h"
#include <climits>
#include <cmath>

namespace {
void deliver(SWHWindow *window, const SWHKey &key) {
  auto event = std::make_unique<SWHEvent>();
  event->header = swh_header(window, SWKeyboard);
  event->snapshot = swh_snapshot(window);
  event->keyboard = key.value;
  event->text = key.text;
  swh_enqueue(window->app, std::move(event));
}
} // namespace

void swh_modifiers(SWHWindow *window, int64_t flags) {
  if (window->modifiers == flags)
    return;
  window->modifiers = flags;
  auto event = std::make_unique<SWHEvent>();
  event->header = swh_header(window, 11);
  event->keyboard.modifiers = flags;
  swh_enqueue(window->app, std::move(event));
}

void swh_cancel_keys(SWHWindow *window) {
  for (auto &[code, key] : window->keys) {
    key.value.pressed = 0;
    key.value.repeat = 0;
    key.value.synthetic = 1;
    deliver(window, key);
  }
  window->keys.clear();
  swh_modifiers(window, 0);
}

void swh_keyboard(SWHWindow *window, SWHKeyboard value) {
  const auto &old = window->keyboard;
  if (old.state == value.state && old.x == value.x && old.y == value.y &&
      old.width == value.width && old.height == value.height)
    return;
  window->keyboard = value;
  auto event = std::make_unique<SWHEvent>();
  event->header = swh_header(window, 22);
  event->data.flags = value.state;
  event->data.x = value.x;
  event->data.y = value.y;
  event->data.z = value.width;
  event->data.w = value.height;
  swh_enqueue(window->app, std::move(event));
}

extern "C" int64_t scoop_window_hmos_key(void *pointer, uint32_t code,
                                         int32_t pressed, uint32_t scalar,
                                         int64_t flags) {
  auto *window = static_cast<SWHWindow *>(pointer);
  if (code > INT32_MAX || scalar > 0x10ffff ||
      (scalar >= 0xd800 && scalar <= 0xdfff))
    return -4;
  if (!window->component || !swh_snapshot(window).focused)
    return 0;
  try {
    swh_modifiers(window, flags);
    auto found = window->keys.find(static_cast<int32_t>(code));
    if (!pressed && found == window->keys.end())
      return 0;
    SWHKey key = found == window->keys.end() ? SWHKey{} : found->second;
    key.value.physical_code = key.value.logical_code = code;
    key.value.modifiers = flags;
    key.value.pressed = pressed != 0;
    key.value.repeat = pressed && found != window->keys.end();
    char16_t text[2];
    size_t size = 0;
    if (pressed) {
      key.text.clear();
      scalar = swh_key_scalar(code, scalar, flags);
    }
    if (pressed && scalar >= 0x20 && scalar != 0x7f) {
      size = 1;
      if (scalar <= 0xffff) {
        text[0] = static_cast<char16_t>(scalar);
      } else {
        const uint32_t pair = scalar - 0x10000;
        text[0] = static_cast<char16_t>(0xd800 + (pair >> 10));
        text[1] = static_cast<char16_t>(0xdc00 + (pair & 0x3ff));
        size = 2;
      }
      key.text = swh_utf8(text, size);
    }
    deliver(window, key);
    // Only onKeyEvent keys left unconsumed by the IME can reach this path.
    // Use the editor's range and native sequence, including edits still queued.
    auto *editor = window->editor;
    if (size && swh_should_commit(code, scalar, flags, editor && editor->input,
                                  editor && editor->markedStart >= 0))
      swh_text_replace(editor, text, size, -1, -1, false);
    if (pressed)
      window->keys[static_cast<int32_t>(code)] = std::move(key);
    else
      window->keys.erase(found);
    return 0;
  } catch (...) {
    return 1;
  }
}

extern "C" int64_t scoop_window_hmos_keyboard(void *pointer, int32_t state,
                                              double x, double y, double width,
                                              double height) {
  if (state < 0 || state > 3 || !std::isfinite(x) || !std::isfinite(y) ||
      !std::isfinite(width) || !std::isfinite(height) || width < 0 ||
      height < 0)
    return -4;
  try {
    swh_keyboard(static_cast<SWHWindow *>(pointer),
                 state == 3 ? SWHKeyboard{state, x, y, width, height}
                            : SWHKeyboard{state, 0, 0, 0, 0});
    return 0;
  } catch (...) {
    return 1;
  }
}
