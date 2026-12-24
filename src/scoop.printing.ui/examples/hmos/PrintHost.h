#pragma once

#include <cstdint>
#include <napi/native_api.h>

// Include after the generated host defines send() and undefined(). send()
// must synchronously invoke the *current scene* on the originating UI thread.
struct PrintRegistration {
  napi_env env;
  napi_value dispatcher;
};
struct PrintEvent {
  int64_t token;
  int32_t status;
};

static napi_value registerPrinter(napi_env env, napi_callback_info info) {
  size_t n = 1;
  PrintRegistration args{env, nullptr};
  if (napi_get_cb_info(env, info, &n, &args.dispatcher, nullptr, nullptr) !=
          napi_ok ||
      n != 1) {
    napi_throw_error(env, nullptr, "Expected a print dispatcher");
    return nullptr;
  }
  return send(env, 8, &args) ? undefined(env) : nullptr;
}

static napi_value reportPrinter(napi_env env, napi_callback_info info) {
  size_t n = 2;
  napi_value args[2]{};
  PrintEvent event{};
  if (napi_get_cb_info(env, info, &n, args, nullptr, nullptr) != napi_ok ||
      n != 2 || napi_get_value_int64(env, args[0], &event.token) != napi_ok ||
      napi_get_value_int32(env, args[1], &event.status) != napi_ok) {
    napi_throw_error(env, nullptr, "Expected a print event");
    return nullptr;
  }
  return send(env, 9, &event) ? undefined(env) : nullptr;
}

static napi_value unregisterPrinter(napi_env env, napi_callback_info) {
  return send(env, 10, nullptr) ? undefined(env) : nullptr;
}

static napi_status installPrintHandlers(napi_env env, napi_value exports) {
  const napi_property_descriptor handlers[] = {
      {"registerPrinter", nullptr, registerPrinter, nullptr, nullptr, nullptr,
       napi_default, nullptr},
      {"reportPrinter", nullptr, reportPrinter, nullptr, nullptr, nullptr,
       napi_default, nullptr},
      {"unregisterPrinter", nullptr, unregisterPrinter, nullptr, nullptr,
       nullptr, napi_default, nullptr}};
  return napi_define_properties(
      env, exports, sizeof(handlers) / sizeof(handlers[0]), handlers);
}
