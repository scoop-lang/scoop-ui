#ifndef SCOOP_WINDOW_HMOS_INTERNAL_H
#define SCOOP_WINDOW_HMOS_INTERNAL_H
#include "../events.h"
#include "desktop_input.h"
#include "../preferences.h"
#include "../egl/include/scoop_window_egl.h"
#include <ace/xcomponent/native_interface_xcomponent.h>
#include <arkui/native_type.h>
#include <memory>
#include <mutex>
#include <native_window/external_window.h>
#include <string>
#include <unordered_map>
#include <uv.h>
#include <vector>

using SWHCallback = int32_t (*)(void *, int32_t);
struct SWHSnapshot {
  double width, height, scale, top, left, bottom, right;
  int32_t visible, focused, occluded, dark;
  int32_t pixel_width, pixel_height;
};
struct SWHTextEdit {
  SWTextEditData value{};
  std::string text;
};
struct SWHEvent {
  SWEventHeader header{};
  SWEventData data{};
  SWContactData contact{};
  SWKeyboardData keyboard{};
  SWPointerData pointer{};
  SWHSnapshot snapshot{};
  std::string text;
  std::vector<SWHTextEdit> edits;
  SWHEvent *next = nullptr;
};
struct SWHApplication {
  uv_loop_t *loop = nullptr;
  uv_thread_t owner;
  uv_async_t async{};
  uv_timer_t timer{};
  int handles = 0;
  SWHCallback callback = nullptr;
  void *context = nullptr;
  std::mutex mutex;
  SWHEvent *first = nullptr, *last = nullptr;
  SWInteractionPreferences preferences = sw_unknown_preferences();
};
struct SWHText;
struct SWHKey {
  SWKeyboardData value{};
  std::string text;
};
struct SWHKeyboard {
  int32_t state;
  double x, y, width, height;
};
namespace swhax {
class Host;
}
namespace swh {
class Overlay;
}
struct SWHWindow {
  SWHApplication *app = nullptr;
  int64_t identity = 0;
  OH_NativeXComponent *component = nullptr;
  ArkUI_ContextHandle context = nullptr;
  void *environment = nullptr;
  OHNativeWindow *surface = nullptr;
  uint64_t generation = 0;
  int32_t width = 0, height = 0;
  int32_t viewportWidth = -1, viewportHeight = -1;
  double scale = 1, top = 0, left = 0, bottom = 0, right = 0, screenX = 0,
         screenY = 0;
  bool foreground = true, focused = true, surfaceVisible = true, dark = false;
  int32_t textCommands = 0;
  int64_t nextContact = 1;
  SWHPointerState mouse{};
  bool touchAsMouse = false;
  std::unordered_map<int32_t, SWContactData> contacts;
  std::unordered_map<int32_t, SWHKey> keys;
  SWHKeyboard keyboard{};
  int64_t modifiers = 0;
  void *renderer = nullptr;
  SWHText *editor = nullptr;
  std::weak_ptr<swhax::Host> accessibility;
  swh::Overlay *editMenu = nullptr, *dragPreview = nullptr;
};

SWHSnapshot swh_snapshot(SWHWindow *window);
SWEventHeader swh_header(SWHWindow *window, int32_t kind);
void swh_enqueue(SWHApplication *app, std::unique_ptr<SWHEvent> event);
void swh_emit(SWHWindow *window, int32_t kind);
void swh_cancel_contacts(SWHWindow *window, int32_t reason);
void swh_cancel_keys(SWHWindow *window);
void swh_modifiers(SWHWindow *window, int64_t flags);
void swh_touch(OH_NativeXComponent *component, void *surface);
void swh_focus(OH_NativeXComponent *component, void *surface);
void swh_blur(OH_NativeXComponent *component, void *surface);
SWHWindow *swh_find(OH_NativeXComponent *component);
void swh_text_close(SWHWindow *window);
void swh_text_deactivate(SWHWindow *window);
void swh_text_configure(SWHWindow *window);
void swh_keyboard(SWHWindow *window, SWHKeyboard value);
int swh_ax_bind(SWHWindow *window);
void swh_ax_unbind(SWHWindow *window);
void swh_ax_refresh(SWHWindow *window);
void swh_overlay_unbind(SWHWindow *window);
[[noreturn]] void swh_failure(const char *message);
extern "C" void scoop_window_scene_unbind(void *pointer);
#endif
