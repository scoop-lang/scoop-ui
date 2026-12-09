#ifndef SCOOP_WINDOW_HMOS_TEXT_H
#define SCOOP_WINDOW_HMOS_TEXT_H
#include "window.h"
#include <inputmethod/inputmethod_attach_options_capi.h>
#include <inputmethod/inputmethod_controller_capi.h>
#include <inputmethod/inputmethod_cursor_info_capi.h>
#include <inputmethod/inputmethod_inputmethod_proxy_capi.h>
#include <inputmethod/inputmethod_text_config_capi.h>
#include <inputmethod/inputmethod_text_editor_proxy_capi.h>

struct SWHTextNotifications;
struct SWHText {
  SWHWindow *window;
  InputMethod_TextEditorProxy *proxy = nullptr;
  InputMethod_InputMethodProxy *input = nullptr;
  std::shared_ptr<SWHTextNotifications> notifications;
  int64_t connection = 0, sequence = 0, applied = 0, revision = -1;
  std::u16string text, published;
  int32_t anchor = 0, cursor = 0, markedStart = -1, markedEnd = -1;
  int32_t publishedAnchor = 0, publishedCursor = 0, publishedMarkedStart = -1,
          publishedMarkedEnd = -1;
  int32_t purpose = 0, keyboard = 0;
  bool caretKnown = false;
  double caretX = 0, caretY = 0, caretWidth = 0, caretHeight = 0;
};
SWHText *swh_editor(InputMethod_TextEditorProxy *proxy);
void swh_register_editor(SWHText *editor);
void swh_unregister_editor(SWHText *editor);
std::u16string swh_utf16(const uint8_t *text, int64_t length);
std::string swh_utf8(const char16_t *text, size_t length);
int32_t swh_utf16_offset(const uint8_t *text, int64_t length, int64_t position);
int64_t swh_utf8_offset(const std::u16string &text, int32_t position);
bool swh_boundary(const std::u16string &text, int32_t position);
void swh_text_batch(SWHText *editor, SWHTextEdit edit);
void swh_text_batch(SWHText *editor, std::vector<SWHTextEdit> edits);
void swh_text_replace(SWHText *editor, const char16_t *text, size_t length,
                      int32_t start, int32_t end, bool preview);
void swh_text_callbacks(SWHText *editor);
InputMethod_TextInputType swh_input_type(int purpose);
InputMethod_EnterKeyType swh_enter_type(int purpose);
int64_t swh_cursor(SWHText *editor);
void swh_text_enabled(SWHText *editor, bool value);
void swh_input_attach(SWHText *editor);
void swh_input_detach(SWHText *editor);
void swh_input_selection(SWHText *editor);
#endif
