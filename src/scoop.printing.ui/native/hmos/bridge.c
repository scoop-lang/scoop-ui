#include <napi/native_api.h>
#include <stdint.h>
#include <string.h>

// Only an ArkTS function reference crosses the host callback boundary. The
// host routes status events back to the owning scene using a numeric token.
napi_ref scoop_print_harmony_bind(napi_env env, napi_value dispatch) {
  napi_valuetype type;
  napi_ref ref = NULL;
  if (!env || !dispatch || napi_typeof(env, dispatch, &type) != napi_ok ||
      type != napi_function ||
      napi_create_reference(env, dispatch, 1, &ref) != napi_ok)
    return NULL;
  return ref;
}

void scoop_print_harmony_unbind(napi_env env, napi_ref ref) {
  napi_delete_reference(env, ref);
}

// On failure distinguish errors *before* dispatch from exceptions after the
// host may have started the print UI. A null PDF means request cancellation.
int32_t scoop_print_harmony_send(napi_env env, napi_ref ref, int64_t token,
                                 const void *pdf, int64_t length) {
  napi_handle_scope scope = NULL;
  if (length < 0 || napi_open_handle_scope(env, &scope) != napi_ok)
    return 0;
  napi_value fn = NULL, receiver = NULL, args[2] = {NULL, NULL};
  void *copy = NULL;
  int32_t result = 0;
  if (napi_get_reference_value(env, ref, &fn) == napi_ok &&
      napi_get_undefined(env, &receiver) == napi_ok &&
      napi_create_int64(env, token, &args[0]) == napi_ok &&
      (!pdf || napi_create_arraybuffer(env, (size_t)length, &copy, &args[1]) ==
                   napi_ok)) {
    if (pdf)
      memcpy(copy, pdf, (size_t)length);
    else
      args[1] = receiver;
    result = napi_call_function(env, receiver, fn, 2, args, NULL) == napi_ok
                 ? 1
                 : -1;
  }
  bool pending = false;
  if (napi_is_exception_pending(env, &pending) == napi_ok && pending) {
    napi_value error = NULL;
    napi_get_and_clear_last_exception(env, &error);
    if (result == 1)
      result = -1;
  }
  napi_close_handle_scope(env, scope);
  return result;
}
