#include "AppApi.h"
#include "scoop_app.h"
#include <ace/xcomponent/native_interface_xcomponent.h>
#include <arkui/native_node_napi.h>
#include <cstdio>
#include <dlfcn.h>
#include <napi/native_api.h>
#include <native_window/external_window.h>
#include <string>
#include <utility>
#include <uv.h>

namespace {
ScoopSceneApi app{};
OH_NativeXComponent *component = nullptr;
OHNativeWindow *surface = nullptr;
void *library = nullptr;
bool attempted = false;
std::string language, failure;
ScoopView view{1, 1, 0, 0, 0, 0, 0, 0, -1, -1, 1, 1, 0, -1, 0, nullptr, 0};

napi_value undefined(napi_env env) {
  napi_value value = nullptr;
  napi_get_undefined(env, &value);
  return value;
}
void reportError(const uint8_t *bytes, int64_t length) {
  failure.assign(reinterpret_cast<const char *>(bytes),
                 static_cast<size_t>(length));
  std::fwrite(bytes, 1, static_cast<size_t>(length), stderr);
  std::fputc('\n', stderr);
}
void throwText(napi_env env, const char *bytes, size_t length) {
  napi_value message = nullptr, error = nullptr;
  if (napi_create_string_utf8(env, bytes, length, &message) == napi_ok &&
      napi_create_error(env, nullptr, message, &error) == napi_ok)
    napi_throw(env, error);
}
bool send(napi_env env, int operation, const void *input = nullptr) {
  if (!app.invoke || app.invoke(operation, input, app.context))
    return true;
  const auto message =
      failure.empty() ? std::string("Scoop scene callback failed") : failure;
  throwText(env, message.data(), message.size());
  return false;
}
bool publishView(napi_env env) {
  view.language = reinterpret_cast<const uint8_t *>(language.data());
  view.languageLength = static_cast<int64_t>(language.size());
  return send(env, ScoopUpdate, &view);
}
bool initialize(napi_env env) {
  if (app.invoke)
    return true;
  if (attempted) {
    napi_throw_error(env, nullptr, "Scoop initialization previously failed");
    return false;
  }
  attempted = true;
  uv_loop_t *loop = nullptr;
  if (napi_get_uv_event_loop(env, &loop) != napi_ok) {
    napi_throw_error(env, nullptr, "The Harmony UI loop is unavailable");
    return false;
  }
  library = dlopen("libscoop_app.so", RTLD_NOW | RTLD_LOCAL);
  if (!library) {
    napi_throw_error(env, nullptr, dlerror());
    return false;
  }
  auto init = reinterpret_cast<decltype(&scoop_app_init)>(
      dlsym(library, "scoop_app_init"));
  ScoopHostApi host{loop, env, reportError};
  ScoopAppError error{};
  if (!init || init(&host, &app, &error) != SCOOP_APP_INIT_OK) {
    if (error.bytes)
      throwText(env, reinterpret_cast<const char *>(error.bytes),
                static_cast<size_t>(error.length));
    else
      napi_throw_error(env, nullptr, "Scoop initialization failed");
    return false;
  }
  return true;
}
void releaseSurface() {
  if (surface)
    OH_NativeWindow_NativeObjectUnreference(surface);
  surface = nullptr;
}
void created(OH_NativeXComponent *, void *pointer) {
  releaseSurface();
  surface = static_cast<OHNativeWindow *>(pointer);
  if (surface)
    OH_NativeWindow_NativeObjectReference(surface);
}
void destroyed(OH_NativeXComponent *, void *) { releaseSurface(); }
OH_NativeXComponent_Callback callbacks{created, created, destroyed, nullptr};

napi_value connect(napi_env env, napi_callback_info info) {
  size_t count = 1;
  napi_value arg = nullptr;
  ArkUI_ContextHandle context = nullptr;
  if (!component ||
      napi_get_cb_info(env, info, &count, &arg, nullptr, nullptr) != napi_ok ||
      count != 1 || OH_ArkUI_GetContextFromNapiValue(env, arg, &context)) {
    napi_throw_error(env, nullptr, "Invalid XComponent context");
    return nullptr;
  }
  if (!initialize(env))
    return nullptr;
  ScoopBinding binding{component, context, surface};
  return publishView(env) && send(env, ScoopBind, &binding) ? undefined(env)
                                                            : nullptr;
}
bool number(napi_env env, napi_value object, const char *key, double *value) {
  napi_value property = nullptr;
  return napi_get_named_property(env, object, key, &property) == napi_ok &&
         napi_get_value_double(env, property, value) == napi_ok;
}
bool integer(napi_env env, napi_value object, const char *key, int32_t *value) {
  napi_value property = nullptr;
  return napi_get_named_property(env, object, key, &property) == napi_ok &&
         napi_get_value_int32(env, property, value) == napi_ok;
}
bool boolean(napi_env env, napi_value object, const char *key, int32_t *value) {
  napi_value property = nullptr;
  bool result = false;
  if (napi_get_named_property(env, object, key, &property) != napi_ok ||
      napi_get_value_bool(env, property, &result) != napi_ok)
    return false;
  *value = result;
  return true;
}
napi_value update(napi_env env, napi_callback_info info) {
  size_t count = 1, length = 0;
  napi_value object = nullptr, text = nullptr;
  ScoopView next = view;
  if (napi_get_cb_info(env, info, &count, &object, nullptr, nullptr) !=
          napi_ok ||
      count != 1 || !number(env, object, "scale", &next.scale) ||
      !number(env, object, "textScale", &next.textScale) ||
      !number(env, object, "x", &next.x) ||
      !number(env, object, "y", &next.y) ||
      !number(env, object, "top", &next.top) ||
      !number(env, object, "left", &next.left) ||
      !number(env, object, "bottom", &next.bottom) ||
      !number(env, object, "right", &next.right) ||
      !integer(env, object, "width", &next.width) ||
      !integer(env, object, "height", &next.height) ||
      !boolean(env, object, "focused", &next.focused) ||
      !boolean(env, object, "dark", &next.dark) ||
      !boolean(env, object, "reduced", &next.reduced) ||
      !boolean(env, object, "rtl", &next.rtl) ||
      napi_get_named_property(env, object, "language", &text) != napi_ok ||
      napi_get_value_string_utf8(env, text, nullptr, 0, &length) != napi_ok) {
    napi_throw_error(env, nullptr, "Invalid view state");
    return nullptr;
  }
  std::string nextLanguage(length + 1, '\0');
  if (napi_get_value_string_utf8(env, text, nextLanguage.data(),
                                 nextLanguage.size(), &length) != napi_ok)
    return nullptr;
  nextLanguage.resize(length);
  language = std::move(nextLanguage);
  view = next;
  return publishView(env) ? undefined(env) : nullptr;
}
napi_value activity(napi_env env, napi_callback_info info) {
  size_t count = 1;
  napi_value arg = nullptr;
  bool active = false;
  if (napi_get_cb_info(env, info, &count, &arg, nullptr, nullptr) != napi_ok ||
      count != 1 || napi_get_value_bool(env, arg, &active) != napi_ok) {
    napi_throw_error(env, nullptr, "Invalid activity state");
    return nullptr;
  }
  view.foreground = active;
  return publishView(env) ? undefined(env) : nullptr;
}
napi_value unbind(napi_env env, napi_callback_info) {
  const bool success = send(env, ScoopUnbind);
  releaseSurface();
  component = nullptr;
  return success ? undefined(env) : nullptr;
}
napi_value close(napi_env env, napi_callback_info) {
  const bool success = send(env, ScoopClose);
  releaseSurface();
  component = nullptr;
  return success ? undefined(env) : nullptr;
}
napi_value key(napi_env env, napi_callback_info info) {
  size_t count = 4;
  napi_value args[4];
  ScoopKeyInput input{};
  bool pressed = false;
  if (napi_get_cb_info(env, info, &count, args, nullptr, nullptr) != napi_ok ||
      count != 4 ||
      napi_get_value_uint32(env, args[0], &input.code) != napi_ok ||
      napi_get_value_bool(env, args[1], &pressed) != napi_ok ||
      napi_get_value_uint32(env, args[2], &input.unicode) != napi_ok ||
      napi_get_value_int32(env, args[3], &input.flags) != napi_ok) {
    napi_throw_error(env, nullptr, "Invalid key input");
    return nullptr;
  }
  input.pressed = pressed;
  return send(env, ScoopKey, &input) ? undefined(env) : nullptr;
}
napi_value keyboard(napi_env env, napi_callback_info info) {
  size_t count = 5;
  napi_value args[5];
  ScoopKeyboardInput input{};
  if (napi_get_cb_info(env, info, &count, args, nullptr, nullptr) != napi_ok ||
      count != 5 ||
      napi_get_value_int32(env, args[0], &input.state) != napi_ok ||
      napi_get_value_double(env, args[1], &input.x) != napi_ok ||
      napi_get_value_double(env, args[2], &input.y) != napi_ok ||
      napi_get_value_double(env, args[3], &input.width) != napi_ok ||
      napi_get_value_double(env, args[4], &input.height) != napi_ok) {
    napi_throw_error(env, nullptr, "Invalid keyboard state");
    return nullptr;
  }
  return send(env, ScoopKeyboard, &input) ? undefined(env) : nullptr;
}
napi_value keyboardVisible(napi_env env, napi_callback_info) {
  int32_t visible = 0;
  if (!send(env, ScoopKeyboardVisible, &visible))
    return nullptr;
  napi_value value = nullptr;
  napi_get_boolean(env, visible != 0, &value);
  return value;
}
napi_value exports(napi_env env, napi_value object) {
  napi_value external = nullptr;
  if (napi_get_named_property(env, object, OH_NATIVE_XCOMPONENT_OBJ,
                              &external) == napi_ok) {
    OH_NativeXComponent *value = nullptr;
    if (napi_unwrap(env, external, reinterpret_cast<void **>(&value)) ==
            napi_ok &&
        value) {
      component = value;
      if (OH_NativeXComponent_RegisterCallback(value, &callbacks)) {
        napi_throw_error(env, nullptr,
                         "Could not register XComponent callbacks");
        return nullptr;
      }
    }
  }
  const napi_property_descriptor properties[] = {
      {"connect", nullptr, connect, nullptr, nullptr, nullptr, napi_default,
       nullptr},
      {"update", nullptr, update, nullptr, nullptr, nullptr, napi_default,
       nullptr},
      {"activity", nullptr, activity, nullptr, nullptr, nullptr, napi_default,
       nullptr},
      {"unbind", nullptr, unbind, nullptr, nullptr, nullptr, napi_default,
       nullptr},
      {"close", nullptr, close, nullptr, nullptr, nullptr, napi_default,
       nullptr},
      {"key", nullptr, key, nullptr, nullptr, nullptr, napi_default, nullptr},
      {"keyboard", nullptr, keyboard, nullptr, nullptr, nullptr, napi_default,
       nullptr},
      {"keyboardVisible", nullptr, keyboardVisible, nullptr, nullptr, nullptr,
       napi_default, nullptr},
  };
  return napi_define_properties(env, object,
                                sizeof(properties) / sizeof(properties[0]),
                                properties) == napi_ok
             ? object
             : nullptr;
}
napi_module module = {1, 0, nullptr, exports, "scoop_bridge", nullptr, {0}};
} // namespace
extern "C" __attribute__((constructor)) void RegisterScoopBridge() {
  napi_module_register(&module);
}
