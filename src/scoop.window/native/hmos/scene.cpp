#include "window.h"
#include <climits>
#include <cmath>
#include <new>
#include <sys/syscall.h>
#include <unistd.h>

namespace {
std::unordered_map<OH_NativeXComponent *, SWHWindow *> bindings;
void ownerThread() {
  if (syscall(SYS_gettid) != getpid())
    swh_failure("XComponent callback is not on the owner thread");
}
void advance(SWHWindow *window) {
  if (window->generation == UINT64_MAX)
    swh_failure("surface generation exhausted");
  ++window->generation;
}
void replaceSurface(SWHWindow *window, OHNativeWindow *surface) {
  if (surface == window->surface)
    return;
  if (surface && OH_NativeWindow_NativeObjectReference(surface))
    swh_failure("native window retain failed");
  if (window->surface)
    OH_NativeWindow_NativeObjectUnreference(window->surface);
  window->surface = surface;
  advance(window);
}
void activity(SWHWindow *window, SWHSnapshot previous) {
  auto current = swh_snapshot(window);
  if (previous.focused != current.focused)
    swh_emit(window, 4);
  if (previous.occluded != current.occluded)
    swh_emit(window, 5);
}
void geometry(OH_NativeXComponent *component, void *pointer) {
  try {
    auto *window = swh_find(component);
    if (!window)
      return;
    auto previous = swh_snapshot(window);
    uint64_t width = 0, height = 0;
    if (OH_NativeXComponent_GetXComponentSize(component, pointer, &width,
                                              &height) ||
        width > INT_MAX || height > INT_MAX)
      swh_failure("invalid XComponent geometry");
    replaceSurface(window, static_cast<OHNativeWindow *>(pointer));
    if (window->width != static_cast<int32_t>(width) ||
        window->height != static_cast<int32_t>(height))
      advance(window);
    window->width = static_cast<int32_t>(width);
    window->height = static_cast<int32_t>(height);
    window->surfaceVisible = true;
    swh_emit(window, 2);
    activity(window, previous);
  } catch (...) {
    swh_failure("surface creation failed");
  }
}
void destroyed(OH_NativeXComponent *component, void *) {
  try {
    auto *window = swh_find(component);
    if (!window)
      return;
    auto previous = swh_snapshot(window);
    replaceSurface(window, nullptr);
    window->width = window->height = 0;
    activity(window, previous);
    swh_cancel_contacts(window, SWPointerSystemOperation);
    swh_cancel_keys(window);
    swh_text_deactivate(window);
    swh_emit(window, 2);
  } catch (...) {
    swh_failure("surface retirement failed");
  }
}
void shown(OH_NativeXComponent *component, void *) {
  try {
    if (auto *window = swh_find(component)) {
      auto previous = swh_snapshot(window);
      window->surfaceVisible = true;
      advance(window);
      activity(window, previous);
    }
  } catch (...) {
    swh_failure("surface show failed");
  }
}
void hidden(OH_NativeXComponent *component, void *) {
  try {
    if (auto *window = swh_find(component)) {
      auto previous = swh_snapshot(window);
      window->surfaceVisible = false;
      advance(window);
      activity(window, previous);
      swh_cancel_contacts(window, SWPointerSystemOperation);
      swh_cancel_keys(window);
      swh_text_deactivate(window);
    }
  } catch (...) {
    swh_failure("surface hide failed");
  }
}
OH_NativeXComponent_Callback callbacks = {geometry, geometry, destroyed,
                                          swh_touch};
} // namespace
SWHWindow *swh_find(OH_NativeXComponent *component) {
  ownerThread();
  auto found = bindings.find(component);
  return found == bindings.end() ? nullptr : found->second;
}
SWHSnapshot swh_snapshot(SWHWindow *window) {
  auto width =
      window->viewportWidth < 0 ? window->width : window->viewportWidth;
  auto height =
      window->viewportHeight < 0 ? window->height : window->viewportHeight;
  bool visible = window->foreground && window->surface &&
                 window->surfaceVisible && width > 0 && height > 0;
  return {width / window->scale,
          height / window->scale,
          window->scale,
          window->top,
          window->left,
          window->bottom,
          window->right,
          visible,
          window->focused && visible,
          !visible,
          window->dark,
          width,
          height};
}
extern "C" {
void *scoop_window_hmos_scene_create(void *pointer, int64_t identity) {
  auto *window = new (std::nothrow) SWHWindow;
  if (!window)
    return nullptr;
  window->app = static_cast<SWHApplication *>(pointer);
  window->identity = identity;
  return window;
}
int64_t scoop_window_hmos_scene_bind(void *pointer, void *component,
                                     void *context, void *surface,
                                     void *environment) {
  ownerThread();
  auto *window = static_cast<SWHWindow *>(pointer);
  auto *value = static_cast<OH_NativeXComponent *>(component);
  if (!value || !context)
    return -4;
  auto found = bindings.find(value);
  if (found != bindings.end())
    return found->second == window ? 0 : -5;
  scoop_window_hmos_scene_unbind(window);
  try {
    bindings.emplace(value, window);
    window->component = value;
    window->context = static_cast<ArkUI_ContextHandle>(context);
    window->environment = environment;
    int status = OH_NativeXComponent_RegisterCallback(value, &callbacks);
    if (!status)
      status = OH_NativeXComponent_RegisterFocusEventCallback(value, swh_focus);
    if (!status)
      status = OH_NativeXComponent_RegisterBlurEventCallback(value, swh_blur);
    if (!status)
      status = OH_NativeXComponent_RegisterSurfaceShowCallback(value, shown);
    if (!status)
      status = OH_NativeXComponent_RegisterSurfaceHideCallback(value, hidden);
    if (!status)
      status = swh_ax_bind(window);
    if (!status) {
      if (surface)
        geometry(value, surface);
      return 0;
    }
    scoop_window_hmos_scene_unbind(window);
    return status < 0 ? 1 : status;
  } catch (...) {
    scoop_window_hmos_scene_unbind(window);
    return 1;
  }
}
void scoop_window_hmos_scene_unbind(void *pointer) {
  ownerThread();
  auto *window = static_cast<SWHWindow *>(pointer);
  auto previous = swh_snapshot(window);
  swh_ax_unbind(window);
  swh_overlay_unbind(window);
  if (window->component)
    bindings.erase(window->component);
  window->component = nullptr;
  try {
    replaceSurface(window, nullptr);
    window->width = window->height = 0;
    activity(window, previous);
    swh_cancel_contacts(window, SWPointerSystemOperation);
    swh_cancel_keys(window);
    swh_text_deactivate(window);
    window->context = nullptr;
    window->environment = nullptr;
    swh_emit(window, 2);
  } catch (...) {
    swh_failure("component retirement failed");
  }
}
void scoop_window_hmos_scene_destroy(void *pointer) {
  auto *window = static_cast<SWHWindow *>(pointer);
  scoop_window_hmos_scene_unbind(window);
  swh_text_close(window);
  delete window;
}
int64_t scoop_window_hmos_scene_update(
    void *pointer, double scale, int foreground, int focused, int dark,
    double top, double left, double bottom, double right, double textScale,
    double screenX, double screenY, int32_t viewportWidth,
    int32_t viewportHeight, int32_t reduceMotion) {
  auto *window = static_cast<SWHWindow *>(pointer);
  if (!std::isfinite(scale) || scale <= 0)
    return -4;
  try {
    auto previous = swh_snapshot(window);
    bool geometryChanged = scale != window->scale || top != window->top ||
                           left != window->left || bottom != window->bottom ||
                           right != window->right ||
                           viewportWidth != window->viewportWidth ||
                           viewportHeight != window->viewportHeight;
    bool activityChanged = bool(foreground) != window->foreground ||
                           bool(focused) != window->focused;
    bool themeChanged = bool(dark) != window->dark;
    bool resumed = foreground && !window->foreground;
    bool suspended = !foreground && window->foreground;
    window->screenX = screenX;
    window->screenY = screenY;
    window->scale = scale;
    window->viewportWidth = viewportWidth;
    window->viewportHeight = viewportHeight;
    window->top = top;
    window->left = left;
    window->bottom = bottom;
    window->right = right;
    window->foreground = foreground;
    window->focused = focused;
    window->dark = dark;
    swh_ax_refresh(window);
    if (geometryChanged || activityChanged)
      advance(window);
    activity(window, previous);
    if (!swh_snapshot(window).focused) {
      swh_cancel_contacts(window, SWPointerFocusLost);
      swh_cancel_keys(window);
      swh_text_deactivate(window);
    }
    if (geometryChanged)
      swh_emit(window, 2);
    if (themeChanged)
      swh_emit(window, 6);
    if (resumed)
      swh_emit(window, 101);
    if (suspended)
      swh_emit(window, 102);
    auto &preferences = window->app->preferences;
    if (textScale != preferences.text_scale_factor ||
        reduceMotion != preferences.reduce_motion) {
      preferences.text_scale_factor = textScale;
      preferences.reduce_motion = reduceMotion;
      swh_emit(window, 104);
    }
    return 0;
  } catch (...) {
    return 1;
  }
}
SWHSnapshot scoop_window_hmos_snapshot(void *pointer) {
  return swh_snapshot(static_cast<SWHWindow *>(pointer));
}
ScoopHmosSurface scoop_window_hmos_acquire_surface(void *pointer) {
  auto *window = static_cast<SWHWindow *>(pointer);
  auto snapshot = swh_snapshot(window);
  if (window->surface && OH_NativeWindow_NativeObjectReference(window->surface))
    swh_failure("native window retain failed");
  return {window->surface,
          window->generation,
          window->width,
          window->height,
          window->scale,
          snapshot.visible && window->width > 0 && window->height > 0};
}
int32_t scoop_window_hmos_surface_current(void *pointer, uint64_t generation) {
  auto *window = static_cast<SWHWindow *>(pointer);
  auto viewport = swh_snapshot(window);
  if (window->generation != generation || !swh_snapshot(window).visible ||
      viewport.pixel_width != window->width ||
      viewport.pixel_height != window->height || window->width <= 0 ||
      window->height <= 0)
    return 0;
  uint64_t width = 0, height = 0;
  return window->component &&
         !OH_NativeXComponent_GetXComponentSize(
             window->component, window->surface, &width, &height) &&
         width == static_cast<uint64_t>(window->width) &&
         height == static_cast<uint64_t>(window->height);
}
void *scoop_window_hmos_event_loop(void *pointer) {
  return static_cast<SWHWindow *>(pointer)->app->loop;
}
int32_t scoop_window_hmos_claim_renderer(void *pointer, void *renderer) {
  auto *window = static_cast<SWHWindow *>(pointer);
  if (window->renderer)
    return 0;
  window->renderer = renderer;
  return 1;
}
void scoop_window_hmos_release_renderer(void *pointer, void *renderer) {
  auto *window = static_cast<SWHWindow *>(pointer);
  if (window->renderer == renderer)
    window->renderer = nullptr;
}
}
