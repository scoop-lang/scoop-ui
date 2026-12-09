#include "text.h"
#include <algorithm>

namespace {
struct TextSnapshot {
  int64_t connection, revision, after;
  const uint8_t *text;
  int64_t length, anchor, cursor, markedStart, markedEnd;
};
} // namespace
int64_t swh_cursor(SWHText *editor) {
  if (!editor->input || !editor->caretKnown)
    return 0;
  auto *window = editor->window;
  auto *info = OH_CursorInfo_Create(
      window->screenX + editor->caretX * window->scale,
      window->screenY + editor->caretY * window->scale,
      editor->caretWidth * window->scale, editor->caretHeight * window->scale);
  if (!info)
    return 3;
  auto result = OH_InputMethodProxy_NotifyCursorUpdate(editor->input, info);
  OH_CursorInfo_Destroy(info);
  return result;
}
extern "C" {
int64_t scoop_window_publish_text(void *pointer, TextSnapshot data) {
  auto *editor = static_cast<SWHWindow *>(pointer)->editor;
  if (!editor || !editor->input || data.connection != editor->connection)
    return 1;
  if (data.after < 0 || data.after > editor->sequence ||
      (data.after && data.after < editor->applied) ||
      data.revision < editor->revision)
    return 2;
  try {
    auto text = swh_utf16(data.text, data.length);
    int32_t anchor = swh_utf16_offset(data.text, data.length, data.anchor);
    int32_t cursor = swh_utf16_offset(data.text, data.length, data.cursor);
    int32_t start =
        data.markedStart < 0
            ? -1
            : swh_utf16_offset(data.text, data.length, data.markedStart);
    int32_t end = data.markedEnd < 0 ? -1
                                     : swh_utf16_offset(data.text, data.length,
                                                        data.markedEnd);
    if (editor->revision == data.revision &&
        (editor->published != text || editor->publishedAnchor != anchor ||
         editor->publishedCursor != cursor ||
         editor->publishedMarkedStart != start ||
         editor->publishedMarkedEnd != end))
      return 2;
    if (editor->revision != data.revision)
      editor->caretKnown = false;
    editor->revision = data.revision;
    editor->published = text;
    editor->publishedAnchor = anchor;
    editor->publishedCursor = cursor;
    editor->publishedMarkedStart = start;
    editor->publishedMarkedEnd = end;
    if (data.after)
      editor->applied = data.after;
    if (editor->applied == editor->sequence) {
      editor->text = std::move(text);
      editor->anchor = anchor;
      editor->cursor = cursor;
      editor->markedStart = start;
      editor->markedEnd = end;
      swh_input_selection(editor);
    }
    return 0;
  } catch (...) {
    return 3;
  }
}
int64_t scoop_window_publish_text_caret(void *pointer, int64_t connection,
                                        int64_t revision, bool available,
                                        double x, double y, double width,
                                        double height) {
  auto *editor = static_cast<SWHWindow *>(pointer)->editor;
  if (!editor || !editor->input || editor->connection != connection ||
      editor->revision != revision || editor->sequence != editor->applied)
    return 1;
  editor->caretKnown = available;
  editor->caretX = x;
  editor->caretY = y;
  editor->caretWidth = width;
  editor->caretHeight = height;
  return swh_cursor(editor);
}
int64_t scoop_window_clear_ime_caret(void *pointer) {
  if (auto *editor = static_cast<SWHWindow *>(pointer)->editor)
    editor->caretKnown = false;
  return 0;
}
int64_t scoop_window_ime_caret(void *pointer, double x, double y, double width,
                               double height) {
  auto *editor = static_cast<SWHWindow *>(pointer)->editor;
  if (!editor || !editor->input)
    return 0;
  editor->caretKnown = true;
  editor->caretX = x;
  editor->caretY = y;
  editor->caretWidth = width;
  editor->caretHeight = height;
  return swh_cursor(editor);
}
int64_t scoop_window_text_purpose(void *pointer, int64_t connection,
                                  int32_t purpose) {
  auto *editor = static_cast<SWHWindow *>(pointer)->editor;
  if (!editor || !editor->input || editor->connection != connection)
    return -4;
  editor->purpose = purpose;
  return OH_InputMethodProxy_NotifyConfigurationChange(
      editor->input, swh_enter_type(purpose), swh_input_type(purpose));
}
int64_t scoop_window_keyboard_request(void *pointer, int64_t connection,
                                      int32_t visible, void *) {
  auto *editor = static_cast<SWHWindow *>(pointer)->editor;
  if (!editor || !editor->input || editor->connection != connection)
    return -4;
  return visible ? OH_InputMethodProxy_ShowKeyboard(editor->input)
                 : OH_InputMethodProxy_HideKeyboard(editor->input);
}
SWHKeyboard scoop_window_keyboard_state(void *pointer) {
  return static_cast<SWHWindow *>(pointer)->keyboard;
}
}
