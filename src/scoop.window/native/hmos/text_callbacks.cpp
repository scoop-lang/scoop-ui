#include "text.h"
#include "unicode.h"
#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace {
void check(InputMethod_ErrorCode code) {
  if (code != IME_ERR_OK)
    throw std::runtime_error("input callback registration failed");
}
void config(InputMethod_TextEditorProxy *proxy, InputMethod_TextConfig *value) {
  try {
    auto *editor = swh_editor(proxy);
    if (!editor)
      return;
    check(OH_TextConfig_SetInputType(value, swh_input_type(editor->purpose)));
    check(
        OH_TextConfig_SetEnterKeyType(value, swh_enter_type(editor->purpose)));
    check(OH_TextConfig_SetPreviewTextSupport(value, true));
    check(OH_TextConfig_SetSelection(value,
                                     std::min(editor->anchor, editor->cursor),
                                     std::max(editor->anchor, editor->cursor)));
    check(OH_TextConfig_SetConsumeKeyEvents(value, true));
  } catch (...) {
    swh_failure("input configuration query failed");
  }
}
void insert(InputMethod_TextEditorProxy *proxy, const char16_t *text,
            size_t length) {
  try {
    if (auto *editor = swh_editor(proxy))
      swh_text_replace(editor, text, length, -1, -1, false);
  } catch (...) {
    swh_failure("native text insertion failed");
  }
}
int32_t preview(InputMethod_TextEditorProxy *proxy, const char16_t *text,
                size_t length, int32_t start, int32_t end) {
  try {
    auto *editor = swh_editor(proxy);
    if (!editor)
      return IME_ERR_DETACHED;
    swh_text_replace(editor, text, length, start, end, true);
    return IME_ERR_OK;
  } catch (...) {
    return IME_ERR_PARAMCHECK;
  }
}
void finish(InputMethod_TextEditorProxy *proxy) {
  try {
    auto *editor = swh_editor(proxy);
    if (!editor || editor->markedStart < 0)
      return;
    SWHTextEdit edit;
    edit.value.kind = 2;
    editor->markedStart = editor->markedEnd = -1;
    swh_text_batch(editor, std::move(edit));
  } catch (...) {
    swh_failure("native composition completion failed");
  }
}
void erase(InputMethod_TextEditorProxy *proxy, int32_t length, bool before) {
  try {
    auto *editor = swh_editor(proxy);
    if (!editor || length <= 0)
      return;
    int32_t start = std::min(editor->anchor, editor->cursor),
            end = std::max(editor->anchor, editor->cursor);
    if (start == end) {
      UErrorCode error = U_ZERO_ERROR;
      auto *boundaries = swh_unicode().openBreaks(
          UBRK_CHARACTER, nullptr,
          reinterpret_cast<const UChar *>(editor->text.data()),
          static_cast<int32_t>(editor->text.size()), &error);
      if (U_FAILURE(error) || !boundaries)
        throw std::runtime_error("grapheme query failed");
      if (before) {
        start = std::max(0, start - length);
        if (!swh_boundary(editor->text, start))
          --start;
        if (!swh_unicode().isBoundary(boundaries, start))
          start = swh_unicode().preceding(boundaries, start);
      } else {
        end +=
            std::min(length, static_cast<int32_t>(editor->text.size()) - end);
        if (!swh_boundary(editor->text, end))
          ++end;
        if (!swh_unicode().isBoundary(boundaries, end))
          end = swh_unicode().following(boundaries, end);
      }
      swh_unicode().closeBreaks(boundaries);
    }
    if (start != end)
      swh_text_replace(editor, u"", 0, start, end, false);
  } catch (...) {
    swh_failure("native text deletion failed");
  }
}
void forward(InputMethod_TextEditorProxy *proxy, int32_t length) {
  erase(proxy, length, true);
}
void backward(InputMethod_TextEditorProxy *proxy, int32_t length) {
  erase(proxy, length, false);
}
void select(InputMethod_TextEditorProxy *proxy, int32_t anchor,
            int32_t cursor) {
  try {
    auto *editor = swh_editor(proxy);
    if (!editor || !swh_boundary(editor->text, anchor) ||
        !swh_boundary(editor->text, cursor))
      return;
    std::vector<SWHTextEdit> edits;
    edits.reserve(2);
    if (editor->markedStart >= 0) {
      SWHTextEdit clear;
      clear.value.kind = 2;
      edits.push_back(std::move(clear));
      editor->markedStart = editor->markedEnd = -1;
    }
    SWHTextEdit edit;
    edit.value.kind = 4;
    edit.value.anchor = swh_utf8_offset(editor->text, anchor);
    edit.value.cursor = swh_utf8_offset(editor->text, cursor);
    editor->anchor = anchor;
    editor->cursor = cursor;
    edits.push_back(std::move(edit));
    swh_text_batch(editor, std::move(edits));
  } catch (...) {
    swh_failure("native selection failed");
  }
}
void command(InputMethod_TextEditorProxy *proxy, int32_t code, bool standard) {
  auto *editor = swh_editor(proxy);
  if (!editor)
    return;
  auto event = std::make_unique<SWHEvent>();
  event->header = swh_header(editor->window, standard ? 16 : 15);
  event->data.a = code;
  swh_enqueue(editor->window->app, std::move(event));
}
void enter(InputMethod_TextEditorProxy *proxy, InputMethod_EnterKeyType) {
  try {
    command(proxy, 5, false);
  } catch (...) {
    swh_failure("native enter key failed");
  }
}
void move(InputMethod_TextEditorProxy *proxy, InputMethod_Direction direction) {
  try {
    int code = direction == IME_DIRECTION_LEFT    ? 1
               : direction == IME_DIRECTION_RIGHT ? 2
               : direction == IME_DIRECTION_UP    ? 3
               : direction == IME_DIRECTION_DOWN  ? 4
                                                  : 0;
    if (code)
      command(proxy, code, false);
  } catch (...) {
    swh_failure("native cursor movement failed");
  }
}
void extend(InputMethod_TextEditorProxy *proxy,
            InputMethod_ExtendAction action) {
  try {
    auto *editor = swh_editor(proxy);
    if (!editor)
      return;
    int code = 0, mask = 0;
    switch (action) {
    case IME_EXTEND_ACTION_CUT:
      code = 4;
      mask = 1;
      break;
    case IME_EXTEND_ACTION_COPY:
      code = 5;
      mask = 2;
      break;
    case IME_EXTEND_ACTION_PASTE:
      code = 6;
      mask = 4;
      break;
    case IME_EXTEND_ACTION_SELECT_ALL:
      code = 7;
      mask = 8;
      break;
    default:
      return;
    }
    if (editor->window->textCommands & mask)
      command(proxy, code, true);
  } catch (...) {
    swh_failure("native edit command failed");
  }
}
void status(InputMethod_TextEditorProxy *proxy,
            InputMethod_KeyboardStatus value) {
  try {
    auto *editor = swh_editor(proxy);
    if (!editor)
      return;
    editor->keyboard = value == IME_KEYBOARD_STATUS_SHOW   ? 2
                       : value == IME_KEYBOARD_STATUS_HIDE ? 1
                                                           : 0;
    if (editor->keyboard != 2 || editor->window->keyboard.state != 3)
      swh_keyboard(editor->window, {editor->keyboard, 0, 0, 0, 0});
  } catch (...) {
    swh_failure("keyboard state delivery failed");
  }
}
void query(InputMethod_TextEditorProxy *proxy, int32_t number, char16_t *text,
           size_t *length, bool left) {
  *length = 0;
  auto *editor = swh_editor(proxy);
  if (!editor || number <= 0)
    return;
  int32_t start =
      left ? std::max(0, std::min(editor->anchor, editor->cursor) - number)
           : std::max(editor->anchor, editor->cursor);
  int32_t end =
      left
          ? std::min(editor->anchor, editor->cursor)
          : start + std::min(number,
                             static_cast<int32_t>(editor->text.size()) - start);
  if (!swh_boundary(editor->text, start))
    ++start;
  if (!swh_boundary(editor->text, end))
    --end;
  if (end <= start)
    return;
  *length = static_cast<size_t>(end - start);
  std::memcpy(text, editor->text.data() + start, *length * sizeof(char16_t));
}
void left(InputMethod_TextEditorProxy *proxy, int32_t number, char16_t *text,
          size_t *length) {
  query(proxy, number, text, length, true);
}
void right(InputMethod_TextEditorProxy *proxy, int32_t number, char16_t *text,
           size_t *length) {
  query(proxy, number, text, length, false);
}
int32_t index(InputMethod_TextEditorProxy *proxy) {
  auto *editor = swh_editor(proxy);
  return editor ? editor->cursor : 0;
}
int32_t privateCommand(InputMethod_TextEditorProxy *proxy,
                       InputMethod_PrivateCommand *[], size_t) {
  // The toolkit has no private protocol with an input method. Every required
  // callback must nevertheless be registered before the SDK accepts Attach.
  return swh_editor(proxy) ? IME_ERR_PARAMCHECK : IME_ERR_DETACHED;
}
} // namespace
void swh_text_callbacks(SWHText *editor) {
  auto *proxy = editor->proxy;
  check(OH_TextEditorProxy_SetCallbackInMainThread(proxy, true));
  check(OH_TextEditorProxy_SetGetTextConfigFunc(proxy, config));
  check(OH_TextEditorProxy_SetInsertTextFunc(proxy, insert));
  check(OH_TextEditorProxy_SetDeleteForwardFunc(proxy, forward));
  check(OH_TextEditorProxy_SetDeleteBackwardFunc(proxy, backward));
  check(OH_TextEditorProxy_SetSetPreviewTextFunc(proxy, preview));
  check(OH_TextEditorProxy_SetFinishTextPreviewFunc(proxy, finish));
  check(OH_TextEditorProxy_SetHandleSetSelectionFunc(proxy, select));
  check(OH_TextEditorProxy_SetHandleExtendActionFunc(proxy, extend));
  check(OH_TextEditorProxy_SetSendEnterKeyFunc(proxy, enter));
  check(OH_TextEditorProxy_SetMoveCursorFunc(proxy, move));
  check(OH_TextEditorProxy_SetSendKeyboardStatusFunc(proxy, status));
  check(OH_TextEditorProxy_SetGetLeftTextOfCursorFunc(proxy, left));
  check(OH_TextEditorProxy_SetGetRightTextOfCursorFunc(proxy, right));
  check(OH_TextEditorProxy_SetGetTextIndexAtCursorFunc(proxy, index));
  check(OH_TextEditorProxy_SetReceivePrivateCommandFunc(proxy, privateCommand));
}
