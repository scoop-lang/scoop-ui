#include "window.h"
#include <limits>

namespace android_scene {
void Window::disableEditor() {
  if (!editor.active)
    return;
  editor.active = false;
  invoke("closeEditor", "()V");
  auto &signal = emit(14).data;
  signal.a = editor.id;
  signal.flags = 0;
}

void Window::text(const Input &input, const uint8_t *bytes, int64_t length) {
  if (!editor.active || input.d != editor.id || !snapshot().focused)
    return;
  if (input.a != 0 && input.a != 1 && input.a != 2 && input.a != 4)
    return;
  if (editor.sequence == INT64_MAX)
    failure("Android text event sequence exhausted");

  Edit edit;
  edit.data.kind = input.a;
  if (input.a == 0 || input.a == 1) {
    if (length)
      edit.text.assign(reinterpret_cast<const char *>(bytes), length);
    edit.data.has_replacement = input.b >= 0;
    edit.data.replacement_start = input.b;
    edit.data.replacement_end = input.c;
    edit.data.anchor = edit.data.cursor = -1;
    if (input.a == 0 && input.x >= 0 && input.y >= 0) {
      edit.data.anchor = static_cast<int64_t>(input.x);
      edit.data.cursor = static_cast<int64_t>(input.y);
    }
  } else if (input.a == 4) {
    edit.data.anchor = input.b;
    edit.data.cursor = input.c;
  }
  auto &event = emit(13);
  event.data.a = editor.id;
  if (editor.revision >= 0 && editor.sequence == editor.applied) {
    event.data.flags = 1;
    event.data.b = editor.revision;
  }
  event.data.c = ++editor.sequence;
  event.edits.push_back(std::move(edit));
  if (input.a == 1 && input.x >= 0 && input.y >= 0) {
    Edit selection;
    selection.data.kind = 4;
    selection.data.anchor = static_cast<int64_t>(input.x);
    selection.data.cursor = static_cast<int64_t>(input.y);
    event.edits.push_back(std::move(selection));
  }
}
} // namespace android_scene

using namespace android_scene;
namespace {
struct TextSnapshot {
  int64_t connection, revision, after;
  const uint8_t *text;
  int64_t length, anchor, cursor, markedStart, markedEnd;
};
int64_t caret(Window &window, bool available, double x, double y, double w,
              double h) {
  if (!window.editor.active)
    return 0;
  return window.invoke("caret", "(ZFFFF)V", static_cast<jboolean>(available),
                       static_cast<jfloat>(x * window.scale),
                       static_cast<jfloat>(y * window.scale),
                       static_cast<jfloat>(w * window.scale),
                       static_cast<jfloat>(h * window.scale))
             ? 0
             : 3;
}
} // namespace

extern "C" {
int32_t scoop_window_ime_allowed(void *pointer, int32_t allowed) {
  auto &window = *static_cast<Window *>(pointer);
  if (!allowed) {
    window.disableEditor();
    return 0;
  }
  if (window.editor.active)
    return 0;
  if (!window.snapshot().focused || window.editor.id == INT32_MAX)
    return -2;
  auto id = static_cast<int32_t>(window.editor.id + 1);
  window.editor = {};
  window.editor.id = id;
  window.editor.active = true;
  if (!window.invoke("startEditor", "(I)V", id)) {
    window.editor.active = false;
    return 1;
  }
  auto &event = window.emit(14);
  event.data.a = id;
  event.data.flags = 1;
  return 0;
}
int64_t scoop_window_text_count(void *event) {
  return static_cast<int64_t>(static_cast<Event *>(event)->edits.size());
}
SWTextEditData scoop_window_text_edit(void *event, int64_t index) {
  auto &edit =
      static_cast<Event *>(event)->edits.at(static_cast<size_t>(index));
  auto result = edit.data;
  result.text = reinterpret_cast<const uint8_t *>(edit.text.data());
  result.text_length = static_cast<int64_t>(edit.text.size());
  return result;
}
void scoop_window_text_commands(void *pointer, int32_t flags) {
  static_cast<Window *>(pointer)->commands = flags;
}
int64_t scoop_window_publish_text(void *pointer, TextSnapshot data) {
  auto &window = *static_cast<Window *>(pointer);
  auto &editor = window.editor;
  if (!editor.active || data.connection != editor.id)
    return 1;
  if (data.after < 0 || data.after > editor.sequence ||
      (data.after && data.after < editor.applied) ||
      data.revision < editor.revision || data.length > INT32_MAX)
    return 2;
  auto applied = data.after ? data.after : editor.applied;
  if (applied == editor.sequence) {
    auto bytes = window.bytes(data.text, data.length);
    if (!bytes)
      return 3;
    bool ok = window.invoke(
        "publishText", "([BIIII)V", bytes, static_cast<int>(data.anchor),
        static_cast<int>(data.cursor), static_cast<int>(data.markedStart),
        static_cast<int>(data.markedEnd));
    window.env->DeleteLocalRef(bytes);
    if (!ok)
      return 3;
  }
  editor.applied = applied;
  editor.revision = data.revision;
  return 0;
}
int64_t scoop_window_publish_text_caret(void *pointer, int64_t connection,
                                        int64_t revision, bool available,
                                        double x, double y, double w,
                                        double h) {
  auto &window = *static_cast<Window *>(pointer);
  auto &editor = window.editor;
  if (!editor.active || editor.id != connection ||
      editor.revision != revision || editor.applied != editor.sequence)
    return 1;
  return caret(window, available, x, y, w, h);
}
int64_t scoop_window_clear_ime_caret(void *pointer) {
  return caret(*static_cast<Window *>(pointer), false, 0, 0, 0, 0);
}
int64_t scoop_window_ime_caret(void *pointer, double x, double y, double width,
                               double height) {
  return caret(*static_cast<Window *>(pointer), true, x, y, width, height);
}
int64_t scoop_window_text_purpose(void *pointer, int64_t connection,
                                  int32_t purpose) {
  auto &window = *static_cast<Window *>(pointer);
  if (!window.editor.active || window.editor.id != connection)
    return -4;
  window.editor.purpose = purpose;
  return window.invoke("purpose", "(I)V", purpose) ? 0 : 1;
}
int64_t scoop_window_keyboard_request(void *pointer, int64_t connection,
                                      int32_t visible, void *) {
  auto &window = *static_cast<Window *>(pointer);
  if (!window.editor.active || window.editor.id != connection)
    return -4;
  return window.invoke("keyboard", "(Z)V", static_cast<jboolean>(visible)) ? 0
                                                                           : 1;
}
Keyboard scoop_window_keyboard_state(void *pointer) {
  return static_cast<Window *>(pointer)->keyboard;
}
}
