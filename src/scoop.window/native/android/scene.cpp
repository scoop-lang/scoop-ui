#include "window.h"
#include <android/native_window_jni.h>
#include <cmath>
#include <limits>
#include <new>
#include <unistd.h>

namespace android_scene {
static thread_local Window *focusedWindow = nullptr;
Window *current() { return focusedWindow; }

bool Window::clearException() const {
  if (!env->ExceptionCheck())
    return false;
  env->ExceptionDescribe();
  env->ExceptionClear();
  return true;
}

jmethodID Window::method(const char *name, const char *signature) const {
  if (!view)
    return nullptr;
  jclass type = env->GetObjectClass(view);
  if (clearException() || !type)
    return nullptr;
  jmethodID id = env->GetMethodID(type, name, signature);
  env->DeleteLocalRef(type);
  return clearException() ? nullptr : id;
}

jbyteArray Window::bytes(const uint8_t *text, int64_t length) const {
  if (!view || length < 0 || length > INT32_MAX)
    return nullptr;
  auto data = env->NewByteArray(static_cast<jsize>(length));
  if (clearException() || !data)
    return nullptr;
  if (length)
    env->SetByteArrayRegion(data, 0, static_cast<jsize>(length),
                            reinterpret_cast<const jbyte *>(text));
  if (clearException()) {
    env->DeleteLocalRef(data);
    return nullptr;
  }
  return data;
}

Snapshot Window::snapshot() const {
  bool visible = foreground && surface && width > 0 && height > 0;
  return {width / scale, height / scale,     scale,    0,    0,     0,     0,
          visible,       focused && visible, !visible, dark, width, height};
}

void Window::activity(Snapshot previous) {
  auto now = snapshot();
  if (now.focused) {
    focusedWindow = this;
  } else if (focusedWindow == this) {
    focusedWindow = nullptr;
  }
  if (previous.focused != now.focused)
    emit(4);
  if (previous.occluded != now.occluded)
    emit(5);
  if (previous.focused && !now.focused) {
    cancel(SWPointerFocusLost);
    disableEditor();
    dismissMenu();
  }
}

void Window::loseSurface() {
  if (!surface)
    return;
  auto previous = snapshot();
  if (renderer && retire(renderer) < 0)
    failure("cannot retire Android EGL surface");
  ANativeWindow_release(surface);
  surface = nullptr;
  width = height = 0;
  ++generation;
  activity(previous);
  emit(2);
}

void Window::unbind() {
  loseSurface();
  if (!view)
    return;
  disableEditor();
  dismissMenu();
  env->DeleteGlobalRef(view);
  view = nullptr;
  env = nullptr;
}

static int64_t dispatch(Window &window, const Input &input, const uint8_t *text,
                        int64_t length) {
  if (!input.view || !input.env || gettid() != getpid())
    return -4;
  if (input.kind == 1) {
    window.unbind();
    window.env = input.env;
    window.view = input.env->NewGlobalRef(input.view);
    return window.clearException() || !window.view ? 1 : 0;
  }
  if (!window.view || !input.env->IsSameObject(window.view, input.view))
    return -1;
  switch (input.kind) {
  case 2: { // Surface replacement or resize
    if (!input.payload || input.a <= 0 || input.b <= 0)
      return -4;
    auto *surface = ANativeWindow_fromSurface(input.env, input.payload);
    if (!surface)
      return 1;
    if (window.surface != surface)
      window.loseSurface();
    auto previous = window.snapshot();
    if (window.surface)
      ANativeWindow_release(window.surface);
    window.surface = surface;
    window.width = input.a;
    window.height = input.b;
    ++window.generation;
    window.activity(previous);
    window.emit(2);
    break;
  }
  case 3:
    window.loseSurface();
    break;
  case 4:
    window.contact(input);
    break;
  case 5:
    window.key(input, text, length);
    break;
  case 6:
    window.text(input, text, length);
    break;
  case 7:
    window.keyboardChanged(input);
    break;
  case 8:
    if (input.b && input.a >= 4 && input.a <= 10)
      window.emit(16).data.a = input.a;
    else
      window.activateMenu(input.a);
    break;
  case 9:
    window.unbind();
    break;
  case 10:
    window.emit(103);
    break;
  case 11:
    return window.accessibleAction(input) ? 0 : -1;
  case 12: { // View density, activity, theme and system preferences
    if (!std::isfinite(input.x) || input.x <= 0 || !std::isfinite(input.y) ||
        input.y <= 0)
      return -4;
    auto previous = window.snapshot();
    bool foreground = window.foreground;
    window.scale = input.x;
    window.foreground = input.a;
    window.focused = input.b;
    window.dark = input.c;
    window.activity(previous);
    if (window.scale != previous.scale)
      window.emit(2);
    if (window.dark != previous.dark)
      window.emit(6);
    if (window.foreground != foreground)
      window.emit(window.foreground ? 101 : 102);
    auto &preferences = window.app->preferences;
    if (input.y != preferences.text_scale_factor ||
        input.d != preferences.reduce_motion) {
      preferences.text_scale_factor = input.y;
      preferences.reduce_motion = input.d;
      window.emit(104);
    }
    break;
  }
  case 17: {
    auto &pen = window.emit(SWPenHover).contact;
    pen.kind = SWContactPen;
    pen.phase = SWContactMoved;
    pen.has_device = true;
    pen.device = input.d;
    pen.modifiers = window.modifiers;
    pen.pen_flags = 4 | (input.c == 2 ? 8 : 0);
    pen.physical_x = input.x;
    pen.physical_y = input.y;
    pen.scale = window.scale;
    pen.x = input.x / window.scale;
    pen.y = input.y / window.scale;
    break;
  }
  case 16:
    window.emit(SWDevicesChanged);
    break;
  case 15: {
    if (input.a < SWPointerEntered || input.a > SWPointerCancelled)
      return -4;
    auto &pointer = window.emit(SWPointer).pointer;
    pointer.kind = input.a;
    pointer.button = input.b;
    pointer.click_count = input.c;
    pointer.modifiers = window.modifiers;
    pointer.physical_x = input.x;
    pointer.physical_y = input.y;
    pointer.x = input.x / window.scale;
    pointer.y = input.y / window.scale;
    pointer.scale = window.scale;
    pointer.delta_x = input.z;
    pointer.delta_y = input.w;
    pointer.cancel_reason = SWPointerSystemOperation;
    break;
  }
  default:
    return -4;
  }
  return 0;
}
} // namespace android_scene

using namespace android_scene;
extern "C" {
void *scoop_window_scene_create(void *pointer, int64_t identity) {
  auto *window = new (std::nothrow) Window;
  if (window) {
    window->app = static_cast<Application *>(pointer);
    window->id = identity;
  }
  return window;
}
int64_t scoop_window_android_dispatch(void *pointer, const Input *input,
                                      const uint8_t *text, int64_t length) {
  try {
    return dispatch(*static_cast<Window *>(pointer), *input, text, length);
  } catch (...) {
    return 1;
  }
}
void scoop_window_scene_unbind(void *pointer) {
  static_cast<Window *>(pointer)->unbind();
}
void scoop_window_scene_destroy(void *pointer) {
  auto *window = static_cast<Window *>(pointer);
  window->unbind();
  delete window;
}
Snapshot scoop_window_mobile_snapshot(void *pointer) {
  return static_cast<Window *>(pointer)->snapshot();
}
ScoopEglSurface scoop_window_egl_acquire_surface(void *pointer) {
  auto &window = *static_cast<Window *>(pointer);
  if (window.surface)
    ANativeWindow_acquire(window.surface);
  return {window.surface, window.generation, window.width,
          window.height,  window.scale,      window.snapshot().visible};
}
int32_t scoop_window_egl_surface_current(void *pointer, uint64_t generation) {
  auto &window = *static_cast<Window *>(pointer);
  return generation == window.generation && window.snapshot().visible &&
         ANativeWindow_getWidth(window.surface) == window.width &&
         ANativeWindow_getHeight(window.surface) == window.height;
}
void *scoop_window_egl_event_loop(void *pointer) {
  return static_cast<Window *>(pointer)->app->loop;
}
int32_t scoop_window_egl_claim_renderer(void *pointer, void *renderer,
                                        int (*retire)(void *)) {
  auto &window = *static_cast<Window *>(pointer);
  if (window.renderer)
    return 0;
  window.renderer = renderer;
  window.retire = retire;
  return 1;
}
void scoop_window_egl_release_renderer(void *pointer, void *renderer) {
  auto &window = *static_cast<Window *>(pointer);
  if (window.renderer == renderer) {
    window.renderer = nullptr;
    window.retire = nullptr;
  }
}
}
