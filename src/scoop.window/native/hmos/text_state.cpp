#include "text.h"
#include "unicode.h"
#include <algorithm>
#include <climits>
#include <stdexcept>

namespace {
std::unordered_map<InputMethod_TextEditorProxy *, SWHText *> editors;
} // namespace
void swh_text_enabled(SWHText *editor, bool value) {
  auto event = std::make_unique<SWHEvent>();
  event->header = swh_header(editor->window, 14);
  event->data.flags = value;
  event->data.a = editor->connection;
  swh_enqueue(editor->window->app, std::move(event));
}
SWHText *swh_editor(InputMethod_TextEditorProxy *proxy) {
  auto entry = editors.find(proxy);
  return entry == editors.end() ? nullptr : entry->second;
}
void swh_register_editor(SWHText *editor) {
  editors.emplace(editor->proxy, editor);
}
void swh_unregister_editor(SWHText *editor) { editors.erase(editor->proxy); }
std::u16string swh_utf16(const uint8_t *text, int64_t length) {
  if (length < 0 || length > INT_MAX)
    throw std::invalid_argument("invalid UTF-8 length");
  UErrorCode error = U_ZERO_ERROR;
  int32_t size = 0;
  swh_unicode().fromUtf8(nullptr, 0, &size,
                         reinterpret_cast<const char *>(text),
                         static_cast<int32_t>(length), &error);
  if (error != U_BUFFER_OVERFLOW_ERROR && U_FAILURE(error))
    throw std::invalid_argument("invalid UTF-8");
  error = U_ZERO_ERROR;
  std::u16string result(static_cast<size_t>(size), u'\0');
  swh_unicode().fromUtf8(reinterpret_cast<UChar *>(result.data()), size,
                         nullptr, reinterpret_cast<const char *>(text),
                         static_cast<int32_t>(length), &error);
  if (U_FAILURE(error))
    throw std::invalid_argument("invalid UTF-8");
  return result;
}
std::string swh_utf8(const char16_t *text, size_t length) {
  if (length > INT_MAX)
    throw std::invalid_argument("invalid UTF-16 length");
  UErrorCode error = U_ZERO_ERROR;
  int32_t size = 0;
  swh_unicode().toUtf8(nullptr, 0, &size, reinterpret_cast<const UChar *>(text),
                       static_cast<int32_t>(length), &error);
  if (error != U_BUFFER_OVERFLOW_ERROR && U_FAILURE(error))
    throw std::invalid_argument("invalid UTF-16");
  error = U_ZERO_ERROR;
  std::string result(static_cast<size_t>(size), '\0');
  swh_unicode().toUtf8(result.data(), size, nullptr,
                       reinterpret_cast<const UChar *>(text),
                       static_cast<int32_t>(length), &error);
  if (U_FAILURE(error))
    throw std::invalid_argument("invalid UTF-16");
  return result;
}
int32_t swh_utf16_offset(const uint8_t *text, int64_t length,
                         int64_t position) {
  if (position < 0 || position > length)
    throw std::invalid_argument("invalid UTF-8 position");
  return static_cast<int32_t>(swh_utf16(text, position).size());
}
bool swh_boundary(const std::u16string &text, int32_t position) {
  return position >= 0 && static_cast<size_t>(position) <= text.size() &&
         !(position > 0 && static_cast<size_t>(position) < text.size() &&
           text[position] >= 0xdc00 && text[position] <= 0xdfff &&
           text[position - 1] >= 0xd800 && text[position - 1] <= 0xdbff);
}
int64_t swh_utf8_offset(const std::u16string &text, int32_t position) {
  if (!swh_boundary(text, position))
    throw std::invalid_argument("invalid UTF-16 position");
  return static_cast<int64_t>(
      swh_utf8(text.data(), static_cast<size_t>(position)).size());
}
void swh_text_batch(SWHText *editor, SWHTextEdit edit) {
  std::vector<SWHTextEdit> edits;
  edits.push_back(std::move(edit));
  swh_text_batch(editor, std::move(edits));
}
void swh_text_batch(SWHText *editor, std::vector<SWHTextEdit> edits) {
  if (editor->sequence == INT64_MAX)
    swh_failure("text sequence exhausted");
  auto event = std::make_unique<SWHEvent>();
  event->header = swh_header(editor->window, 13);
  event->data.a = editor->connection;
  if (editor->revision >= 0 && editor->sequence == editor->applied) {
    event->data.flags = 1;
    event->data.b = editor->revision;
  }
  event->data.c = ++editor->sequence;
  event->edits = std::move(edits);
  editor->caretKnown = false;
  swh_enqueue(editor->window->app, std::move(event));
}
void swh_text_replace(SWHText *editor, const char16_t *text, size_t length,
                      int32_t start, int32_t end, bool preview) {
  if (start < 0 && end < 0) {
    start = editor->markedStart >= 0 ? editor->markedStart
                                     : std::min(editor->anchor, editor->cursor);
    end = editor->markedStart >= 0 ? editor->markedEnd
                                   : std::max(editor->anchor, editor->cursor);
  }
  if (start > end || !swh_boundary(editor->text, start) ||
      !swh_boundary(editor->text, end))
    throw std::invalid_argument("invalid native replacement range");
  if (length > INT_MAX ||
      editor->text.size() - (end - start) > INT_MAX - length)
    throw std::invalid_argument("native text is too long");
  SWHTextEdit edit;
  edit.value.kind = preview ? 0 : 1;
  edit.value.anchor = edit.value.cursor = -1;
  edit.value.has_replacement = 1;
  edit.value.replacement_start = swh_utf8_offset(editor->text, start);
  edit.value.replacement_end = swh_utf8_offset(editor->text, end);
  edit.text = swh_utf8(text, length);
  editor->text.replace(static_cast<size_t>(start),
                       static_cast<size_t>(end - start), text, length);
  editor->anchor = editor->cursor = start + static_cast<int32_t>(length);
  editor->markedStart = preview && length ? start : -1;
  editor->markedEnd = preview && length ? editor->cursor : -1;
  swh_text_batch(editor, std::move(edit));
}
InputMethod_TextInputType swh_input_type(int purpose) {
  switch (purpose) {
  case 1:
    return IME_TEXT_INPUT_TYPE_NUMBER;
  case 2:
    return IME_TEXT_INPUT_TYPE_NUMBER_DECIMAL;
  case 3:
    return IME_TEXT_INPUT_TYPE_EMAIL_ADDRESS;
  case 4:
    return IME_TEXT_INPUT_TYPE_URL;
  case 5:
    return IME_TEXT_INPUT_TYPE_PHONE;
  case 6:
    return IME_TEXT_INPUT_TYPE_VISIBLE_PASSWORD;
  default:
    return IME_TEXT_INPUT_TYPE_TEXT;
  }
}
InputMethod_EnterKeyType swh_enter_type(int purpose) {
  return purpose == 7 ? IME_ENTER_KEY_SEARCH : IME_ENTER_KEY_NEWLINE;
}
void swh_text_deactivate(SWHWindow *window) {
  auto *editor = window->editor;
  if (!editor || !editor->notifications)
    return;
  const bool wasEnabled = editor->input != nullptr;
  swh_input_detach(editor);
  if (window->component)
    OH_NativeXComponent_SetNeedSoftKeyboard(window->component, false);
  swh_keyboard(window, {1, 0, 0, 0, 0});
  if (wasEnabled)
    swh_text_enabled(editor, false);
}
void swh_text_close(SWHWindow *window) {
  swh_text_deactivate(window);
  delete window->editor;
  window->editor = nullptr;
}
void swh_text_configure(SWHWindow *window) {
  auto *editor = window->editor;
  if (editor && editor->input &&
      OH_InputMethodProxy_NotifyConfigurationChange(
          editor->input, swh_enter_type(editor->purpose),
          swh_input_type(editor->purpose)) != IME_ERR_OK)
    swh_failure("input configuration update failed");
}
extern "C" int32_t scoop_window_ime_allowed(void *pointer, int32_t allowed) {
  auto *window = static_cast<SWHWindow *>(pointer);
  if (!allowed) {
    swh_text_deactivate(window);
    return 0;
  }
  if (window->editor && window->editor->notifications)
    return 0;
  if (!window->context || !window->environment || !swh_snapshot(window).focused)
    return -2;
  try {
    int64_t previous = window->editor ? window->editor->connection : 0;
    if (previous == INT64_MAX)
      return -4;
    delete window->editor;
    window->editor = nullptr;
    window->editor = new SWHText;
    window->editor->window = window;
    auto *editor = window->editor;
    editor->connection = previous + 1;
    editor->proxy = OH_TextEditorProxy_Create();
    if (!editor->proxy)
      throw std::runtime_error("input method allocation failed");
    swh_register_editor(editor);
    swh_text_callbacks(editor);
    swh_input_attach(editor);
    return 0;
  } catch (...) {
    auto *editor = window->editor;
    if (editor) {
      swh_text_deactivate(window);
      swh_unregister_editor(editor);
      if (editor->proxy)
        OH_TextEditorProxy_Destroy(editor->proxy);
      editor->proxy = nullptr;
    }
    return 1;
  }
}
extern "C" int64_t scoop_window_text_count(void *event) {
  return static_cast<int64_t>(static_cast<SWHEvent *>(event)->edits.size());
}
extern "C" SWTextEditData scoop_window_text_edit(void *event, int64_t index) {
  const auto &edit =
      static_cast<SWHEvent *>(event)->edits.at(static_cast<size_t>(index));
  auto result = edit.value;
  result.text = reinterpret_cast<const uint8_t *>(edit.text.data());
  result.text_length = static_cast<int64_t>(edit.text.size());
  return result;
}
extern "C" void scoop_window_text_commands(void *pointer, int32_t flags) {
  static_cast<SWHWindow *>(pointer)->textCommands = flags;
}
