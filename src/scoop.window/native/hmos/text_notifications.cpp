#include "text.h"
#include <algorithm>
#include <deque>
#include <functional>
#include <napi/native_api.h>
#include <stdexcept>

struct SWHTextNotifications {
  SWHText *editor = nullptr;
  napi_env environment = nullptr;
  napi_ref controller = nullptr;
  InputMethod_TextEditorProxy *proxy = nullptr;
  InputMethod_InputMethodProxy *input = nullptr;
  ~SWHTextNotifications() {
    if (proxy)
      OH_TextEditorProxy_Destroy(proxy);
    if (controller)
      napi_delete_reference(environment, controller);
  }
};

namespace {
// The system input connection is process-wide. Keep its asynchronous selection
// notifications ordered with native Attach/Detach, including editor
// replacement.
std::deque<std::function<void()>> operations;
bool inFlight = false, draining = false;
void check(napi_status status) {
  if (status != napi_ok)
    throw std::runtime_error("input method JavaScript bridge failed");
}
struct Scope {
  napi_env environment;
  napi_handle_scope handle = nullptr;
  explicit Scope(napi_env value) : environment(value) {
    check(napi_open_handle_scope(environment, &handle));
  }
  ~Scope() { napi_close_handle_scope(environment, handle); }
};
void drain() {
  if (draining)
    return;
  draining = true;
  try {
    while (!inFlight && !operations.empty()) {
      auto operation = std::move(operations.front());
      operations.pop_front();
      operation();
    }
  } catch (...) {
    swh_failure("input method notification dispatch failed");
  }
  draining = false;
}
void enqueue(std::function<void()> operation) {
  operations.push_back(std::move(operation));
  drain();
}
struct Completion {
  std::shared_ptr<SWHTextNotifications> state;
};
napi_value completed(napi_env environment, napi_callback_info information) {
  try {
    size_t count = 1;
    napi_value error = nullptr;
    void *data = nullptr;
    check(napi_get_cb_info(environment, information, &count, &error, nullptr,
                           &data));
    auto *completion = static_cast<Completion *>(data);
    auto state = std::move(completion->state);
    if (!state)
      swh_failure("input method notification completed twice");
    napi_valuetype type = napi_undefined;
    if (count)
      check(napi_typeof(environment, error, &type));
    if (state->editor && type != napi_undefined && type != napi_null) {
      int32_t code = 0;
      napi_value value = nullptr;
      if (napi_get_named_property(environment, error, "code", &value) ==
          napi_ok)
        napi_get_value_int32(environment, value, &code);
      const std::string message =
          "input method selection notification failed: " + std::to_string(code);
      swh_failure(message.c_str());
    }
    inFlight = false;
    drain();
    napi_value result = nullptr;
    check(napi_get_undefined(environment, &result));
    return result;
  } catch (...) {
    swh_failure("input method notification completion failed");
  }
}
void notify(const std::shared_ptr<SWHTextNotifications> &state,
            const std::u16string &text, int32_t start, int32_t end) {
  const auto environment = state->environment;
  Scope scope(environment);
  napi_value controller = nullptr, method = nullptr, result = nullptr;
  napi_value arguments[4]{};
  check(napi_get_reference_value(environment, state->controller, &controller));
  check(napi_get_named_property(environment, controller, "changeSelection",
                                &method));
  check(napi_create_string_utf16(environment, text.data(), text.size(),
                                 &arguments[0]));
  check(napi_create_int32(environment, start, &arguments[1]));
  check(napi_create_int32(environment, end, &arguments[2]));
  auto completion = std::make_unique<Completion>();
  completion->state = state;
  check(napi_create_function(environment, "scoopSelectionComplete",
                             NAPI_AUTO_LENGTH, completed, completion.get(),
                             &arguments[3]));
  check(napi_add_finalizer(
      environment, arguments[3], completion.get(),
      [](napi_env, void *data, void *) {
        delete static_cast<Completion *>(data);
      },
      nullptr, nullptr));
  completion.release();
  inFlight = true;
  check(napi_call_function(environment, controller, method, 4, arguments,
                           &result));
}
} // namespace

void swh_input_attach(SWHText *editor) {
  auto state = std::make_shared<SWHTextNotifications>();
  state->editor = editor;
  state->environment = static_cast<napi_env>(editor->window->environment);
  state->proxy = editor->proxy;
  editor->notifications = state;
  {
    Scope scope(state->environment);
    napi_value module = nullptr, getter = nullptr, controller = nullptr;
    check(napi_load_module(state->environment, "@ohos.inputMethod", &module));
    check(napi_get_named_property(state->environment, module, "getController",
                                  &getter));
    check(napi_call_function(state->environment, module, getter, 0, nullptr,
                             &controller));
    check(napi_create_reference(state->environment, controller, 1,
                                &state->controller));
  }
  enqueue([state] {
    auto *editor = state->editor;
    if (!editor)
      return;
    auto *window = editor->window;
    auto *options = OH_AttachOptions_Create(false);
    if (!options)
      swh_failure("input method options allocation failed");
    const auto result = OH_InputMethodController_AttachWithUIContext(
        window->context, state->proxy, options, &state->input);
    OH_AttachOptions_Destroy(options);
    if (result != IME_ERR_OK)
      swh_failure("input method attach failed");
    editor->input = state->input;
    if (OH_NativeXComponent_SetNeedSoftKeyboard(window->component, true))
      swh_failure("input component configuration failed");
    swh_text_enabled(editor, true);
  });
}
void swh_input_detach(SWHText *editor) {
  auto state = std::move(editor->notifications);
  if (!state)
    return;
  state->editor = nullptr;
  swh_unregister_editor(editor);
  editor->input = nullptr;
  editor->proxy = nullptr;
  enqueue([state] {
    if (state->input) {
      const auto result = OH_InputMethodController_Detach(state->input);
      if (result != IME_ERR_OK && result != IME_ERR_DETACHED)
        swh_failure("input method detach failed");
      state->input = nullptr;
    }
  });
}
void swh_input_selection(SWHText *editor) {
  auto state = editor->notifications;
  const int32_t start = std::min(editor->anchor, editor->cursor);
  const int32_t end = std::max(editor->anchor, editor->cursor);
  enqueue([state, text = editor->text, start, end] {
    if (state->editor)
      notify(state, text, start, end);
  });
}
