#include "window.h"
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <new>
#include <scoop_rt.h>

namespace android_scene {
struct Menu {
  Window *window;
  Callback callback;
  void *context;
  int32_t flags;
  bool shown = false;
};

void Window::activateMenu(int command) {
  if (!menu || !menu->shown)
    return;
  menu->shown = false;
  if (command >= 4 && command <= 10 && (menu->flags & (1 << (command - 4)))) {
    scoop_rt_attach_foreign_thread();
    menu->callback(menu->context, command);
  }
}
void Window::dismissMenu() {
  if (menu) {
    bool dismiss = menu->shown;
    menu->shown = false;
    menu->window = nullptr;
    menu = nullptr;
    if (dismiss)
      invoke("dismissMenu", "()V");
  }
}
} // namespace android_scene

using namespace android_scene;
namespace {
struct Created {
  void *pointer;
  int64_t error;
};
struct ClipboardText {
  uint8_t *bytes;
  int64_t length, error;
};
bool plain(const uint8_t *type, int64_t length) {
  return type && length == 10 && !memcmp(type, "text/plain", 10);
}
} // namespace

extern "C" {
int64_t scoop_window_cursor_icon(void *pointer, int32_t icon) {
  return static_cast<Window *>(pointer)->invoke("cursorIcon", "(I)V", icon)
             ? 0
             : -2;
}
int64_t scoop_window_cursor_visible(void *pointer, int32_t visible) {
  return static_cast<Window *>(pointer)->invoke("cursorVisible", "(Z)V",
                                                static_cast<jboolean>(visible))
             ? 0
             : -2;
}
int64_t scoop_window_haptic_feedback(void *pointer, int32_t pattern) {
  auto *window = static_cast<Window *>(pointer);
  if (pattern < 0 || pattern > 2)
    return -1;
  return window && window->snapshot().focused &&
                 window->invoke("haptic", "(I)V", pattern)
             ? 0
             : 1;
}

Created scoop_window_clipboard_create() {
  auto *value = new (std::nothrow) std::string;
  return {value, value ? 0 : ENOMEM};
}
int64_t scoop_window_clipboard_add(void *pointer, const uint8_t *type,
                                   int64_t typeLength, const uint8_t *bytes,
                                   int64_t length) {
  if (!plain(type, typeLength))
    return -1;
  if (length < 0 || length > INT32_MAX || !pointer || !bytes)
    return EINVAL;
  try {
    static_cast<std::string *>(pointer)->assign(
        reinterpret_cast<const char *>(bytes), length);
    return 0;
  } catch (...) {
    return ENOMEM;
  }
}
int64_t scoop_window_clipboard_write(void *pointer, void *) {
  auto *window = current();
  if (!window)
    return -2;
  auto &text = *static_cast<std::string *>(pointer);
  auto buffer = window->bytes(reinterpret_cast<const uint8_t *>(text.data()),
                              text.size());
  if (!buffer)
    return ENOMEM;
  auto ok = window->invoke("writeClipboard", "([B)V", buffer);
  window->env->DeleteLocalRef(buffer);
  return ok ? 0 : EIO;
}
void scoop_window_clipboard_destroy(void *pointer) {
  delete static_cast<std::string *>(pointer);
}
ClipboardText scoop_window_clipboard_read(const uint8_t *type, int64_t length) {
  if (!plain(type, length))
    return {nullptr, 0, -1};
  auto *window = current();
  if (!window)
    return {nullptr, 0, -2};
  auto get = window->method("readClipboard", "()[B");
  if (!get)
    return {nullptr, 0, EIO};
  auto *env = window->env;
  auto data = static_cast<jbyteArray>(env->CallObjectMethod(window->view, get));
  if (window->clearException())
    return {nullptr, 0, EIO};
  if (!data)
    return {};
  auto size = env->GetArrayLength(data);
  auto *result = static_cast<uint8_t *>(std::malloc(size ? size : 1));
  if (result)
    env->GetByteArrayRegion(data, 0, size, reinterpret_cast<jbyte *>(result));
  env->DeleteLocalRef(data);
  if (!result)
    return {nullptr, 0, ENOMEM};
  if (window->clearException()) {
    std::free(result);
    return {nullptr, 0, EIO};
  }
  return {result, size, 0};
}
void scoop_window_clipboard_release(uint8_t *pointer) { std::free(pointer); }

// The platform exposes a single clipboard, without a PRIMARY selection.
struct PrimaryClaim {
  int64_t generation, error;
};
int32_t scoop_window_primary_flags(void *) { return 0; }
ClipboardText scoop_window_primary_read(void *) { return {}; }
PrimaryClaim scoop_window_primary_claim(void *, const uint8_t *, int64_t) {
  return {};
}
int32_t scoop_window_primary_current(void *, int64_t) { return 0; }
int64_t scoop_window_primary_release(void *, int64_t) { return 0; }

Created scoop_window_mobile_edit_menu_create(void *pointer, Callback callback,
                                             void *context, double x, double y,
                                             double width, double height,
                                             int32_t flags, int32_t system) {
  auto *window = static_cast<Window *>(pointer);
  window->dismissMenu();
  auto *menu = new (std::nothrow) Menu{window, callback, context, flags};
  if (!menu)
    return {nullptr, ENOMEM};
  if (!window->invoke("prepareMenu", "(DDDDZ)V", x * window->scale,
                      y * window->scale, width * window->scale,
                      height * window->scale, static_cast<jboolean>(system))) {
    delete menu;
    return {nullptr, EIO};
  }
  window->menu = menu;
  return {menu, 0};
}
int64_t scoop_window_mobile_edit_menu_add(void *pointer, int32_t role,
                                          const uint8_t *label,
                                          int64_t length) {
  auto *window = static_cast<Menu *>(pointer)->window;
  if (!window)
    return -3;
  auto bytes = window->bytes(label, length);
  if (!bytes)
    return ENOMEM;
  bool ok = window->invoke("addMenuItem", "(I[B)V", role, bytes);
  window->env->DeleteLocalRef(bytes);
  return ok ? 0 : EIO;
}
int64_t scoop_window_mobile_edit_menu_present(void *pointer) {
  auto &menu = *static_cast<Menu *>(pointer);
  if (!menu.window)
    return -3;
  menu.shown = menu.window->invoke("presentMenu", "(I)V", menu.flags);
  return menu.shown ? 0 : EIO;
}
int32_t scoop_window_mobile_edit_menu_pending(void *pointer) {
  return static_cast<Menu *>(pointer)->shown;
}
int64_t scoop_window_mobile_edit_menu_update(void *pointer, int32_t flags) {
  auto &menu = *static_cast<Menu *>(pointer);
  if (!menu.shown || !menu.window || flags == menu.flags)
    return 0;
  menu.flags = flags;
  return menu.window->invoke("updateMenu", "(I)V", flags) ? 0 : EIO;
}
void scoop_window_mobile_edit_menu_close(void *pointer) {
  auto *menu = static_cast<Menu *>(pointer);
  if (menu->window)
    menu->window->dismissMenu();
  delete menu;
}

int64_t scoop_window_drag_preview(void *pointer, int32_t width, int32_t height,
                                  const uint8_t *rgba, double logicalWidth,
                                  double logicalHeight, double hotX,
                                  double hotY) {
  auto &window = *static_cast<Window *>(pointer);
  if (width <= 0 || height <= 0 || width > INT32_MAX / 4 / height || !rgba)
    return -4;
  auto bytes = window.bytes(rgba, static_cast<int64_t>(width) * height * 4);
  if (!bytes)
    return ENOMEM;
  auto ok =
      window.invoke("startDragPreview", "([BIIDDDD)V", bytes, width, height,
                    logicalWidth * window.scale, logicalHeight * window.scale,
                    hotX * window.scale, hotY * window.scale);
  window.env->DeleteLocalRef(bytes);
  return ok ? 0 : EIO;
}
void scoop_window_mobile_drag_position(void *pointer, double x, double y) {
  auto &window = *static_cast<Window *>(pointer);
  window.invoke("dragPosition", "(DD)V", x * window.scale, y * window.scale);
}
void scoop_window_mobile_drag_end(void *pointer) {
  static_cast<Window *>(pointer)->invoke("endDragPreview", "()V");
}
}
