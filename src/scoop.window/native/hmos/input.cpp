#include "unicode.h"
#include "window.h"
#include <climits>
#include <cmath>

namespace {
void pointer(SWHWindow *window, SWPointerData data, int64_t touch = 0) {
  const auto header = swh_header(window, SWPointer);
  auto ms = static_cast<uint32_t>(header.time_seconds * 1000 +
                                  header.time_nanoseconds / 1000000);
  if (!swh_route_pointer(&window->mouse, touch, ms, &data))
    return;
  auto event = std::make_unique<SWHEvent>();
  event->header = header;
  event->snapshot = swh_snapshot(window);
  event->pointer = data;
  swh_enqueue(window->app, std::move(event));
}
void contact(SWHWindow *window, const SWContactData &value) {
  if (window->touchAsMouse && value.kind == SWContactTouch) {
    SWPointerData data{};
    data.kind = value.phase == SWContactBegan       ? SWPointerPressed
                : value.phase == SWContactEnded     ? SWPointerReleased
                : value.phase == SWContactCancelled ? SWPointerCancelled
                                                    : SWPointerMoved;
    data.cancel_reason = value.cancel_reason;
    data.modifiers = value.modifiers;
    data.x = value.x;
    data.y = value.y;
    data.physical_x = value.physical_x;
    data.physical_y = value.physical_y;
    data.scale = value.scale;
    pointer(window, data, value.id);
    return;
  }
  auto event = std::make_unique<SWHEvent>();
  event->header = swh_header(window, SWContact);
  event->snapshot = swh_snapshot(window);
  event->contact = value;
  swh_enqueue(window->app, std::move(event));
}
void focus(OH_NativeXComponent *component, bool focused) {
  auto *window = swh_find(component);
  if (!window || window->focused == focused)
    return;
  window->focused = focused;
  swh_emit(window, 4);
  if (!focused) {
    swh_cancel_contacts(window, SWPointerFocusLost);
    swh_cancel_keys(window);
    swh_text_deactivate(window);
  }
}
void cancelTouches(SWHWindow *window, int32_t reason, bool fingersOnly) {
  for (auto it = window->contacts.begin(); it != window->contacts.end();) {
    auto &value = it->second;
    if (fingersOnly && value.kind != SWContactTouch) {
      ++it;
      continue;
    }
    value.phase = SWContactCancelled;
    value.cancel_reason = reason;
    contact(window, value);
    it = window->contacts.erase(it);
  }
}
} // namespace
void swh_cancel_contacts(SWHWindow *window, int32_t reason) {
  cancelTouches(window, reason, false);
  SWPointerData data{};
  data.kind = SWPointerCancelled;
  data.cancel_reason = reason;
  pointer(window, data);
}
void swh_focus(OH_NativeXComponent *component, void *) {
  try {
    focus(component, true);
  } catch (...) {
    swh_failure("focus delivery failed");
  }
}
void swh_blur(OH_NativeXComponent *component, void *) {
  try {
    focus(component, false);
  } catch (...) {
    swh_failure("blur delivery failed");
  }
}
void swh_touch(OH_NativeXComponent *component, void *surface) {
  try {
    auto *window = swh_find(component);
    if (!window || !swh_snapshot(window).visible)
      return;
    OH_NativeXComponent_TouchEvent input{};
    if (OH_NativeXComponent_GetTouchEvent(component, surface, &input))
      swh_failure("touch query failed");
    // XComponent can also project a hardware mouse click as a touch.
    // Its canonical mouse stream comes from the host's onMouse callback.
    OH_NativeXComponent_EventSourceType source =
        OH_NATIVEXCOMPONENT_SOURCE_TYPE_UNKNOWN;
    if (!OH_NativeXComponent_GetTouchEventSourceType(component, input.id,
                                                     &source) &&
        (source == OH_NATIVEXCOMPONENT_SOURCE_TYPE_MOUSE ||
         source == OH_NATIVEXCOMPONENT_SOURCE_TYPE_TOUCHPAD))
      return;
    if (input.type == OH_NATIVEXCOMPONENT_CANCEL) {
      cancelTouches(window, SWPointerSystemOperation, false);
      return;
    }
    auto found = window->contacts.find(input.id);
    bool began = input.type == OH_NATIVEXCOMPONENT_DOWN;
    if (!began && found == window->contacts.end())
      return;
    if (began && found != window->contacts.end()) {
      auto old = found->second;
      old.phase = SWContactCancelled;
      old.cancel_reason = SWPointerSystemOperation;
      contact(window, old);
    }
    SWContactData value = began ? SWContactData{} : found->second;
    if (began) {
      if (window->nextContact == INT64_MAX)
        swh_failure("contact identity exhausted");
      value.id = window->nextContact++;
      value.kind = SWContactTouch;
      for (uint32_t index = 0;
           index < input.numPoints &&
           index < OH_NATIVE_XCOMPONENT_MAX_TOUCH_POINTS_NUMBER;
           ++index) {
        if (input.touchPoints[index].id != input.id)
          continue;
        OH_NativeXComponent_TouchPointToolType tool =
            OH_NATIVEXCOMPONENT_TOOL_TYPE_UNKNOWN;
        if (!OH_NativeXComponent_GetTouchPointToolType(component, index,
                                                       &tool)) {
          if (tool == OH_NATIVEXCOMPONENT_TOOL_TYPE_MOUSE)
            return;
          if (tool == OH_NATIVEXCOMPONENT_TOOL_TYPE_PEN)
            value.kind = SWContactPen;
        }
      }
    }
    value.phase = began                                  ? SWContactBegan
                  : input.type == OH_NATIVEXCOMPONENT_UP ? SWContactEnded
                                                         : SWContactMoved;
    value.device = input.deviceId;
    value.has_device = 1;
    value.modifiers = window->modifiers;
    value.scale = window->scale;
    value.physical_x = input.x;
    value.physical_y = input.y;
    value.x = input.x / value.scale;
    value.y = input.y / value.scale;
    value.has_pressure = value.kind == SWContactPen &&
                         std::isfinite(input.force) && input.force >= 0 &&
                         input.force <= 1;
    value.pressure = value.has_pressure ? input.force : 0;
    contact(window, value);
    if (value.phase == SWContactEnded)
      window->contacts.erase(input.id);
    else
      window->contacts[input.id] = value;
  } catch (...) {
    swh_failure("touch delivery failed");
  }
}
extern "C" int64_t scoop_window_hmos_touch_as_mouse(void *scene, int enabled) {
  auto *window = static_cast<SWHWindow *>(scene);
  try {
    if (window->touchAsMouse != bool(enabled)) {
      cancelTouches(window, SWPointerSystemOperation, true);
      window->touchAsMouse = enabled;
    }
    return 0;
  } catch (...) {
    return 1;
  }
}

extern "C" int64_t scoop_window_hmos_mouse(void *scene, int action, int button,
                                           double x, double y, double dx,
                                           double dy, int flags) {
  auto *window = static_cast<SWHWindow *>(scene);
  if (!window->component || !swh_snapshot(window).visible)
    return 0;
  try {
    SWPointerData data{};
    data.x = x;
    data.y = y;
    data.scale = window->scale;
    data.physical_x = x * data.scale;
    data.physical_y = y * data.scale;
    if (!std::isfinite(data.physical_x) || !std::isfinite(data.physical_y))
      return -4;
    switch (action) {
    case 0:
    case 1:
      data.kind = action == 0 ? SWPointerPressed : SWPointerReleased;
      data.button = button;
      break;
    case 2:
    case 3:
      data.kind = SWPointerMoved;
      break;
    case 4:
      data.kind = SWPointerEntered;
      break;
    case 5:
      data.kind = SWPointerLeft;
      break;
    case 6:
      sw_pointer_scroll(&data, true, dx, dy, SWScrollNone, SWScrollNone);
      if (!std::isfinite(data.delta_x) || !std::isfinite(data.delta_y))
        return -4;
      break;
    case 13:
      data.kind = SWPointerCancelled;
      data.cancel_reason = SWPointerCaptureLost;
      break;
    default:
      return -4;
    }
    if (flags >= 0)
      swh_modifiers(window, (window->modifiers & ~INT64_C(23)) | flags);
    data.modifiers = window->modifiers;
    pointer(window, data);
    return 0;
  } catch (...) {
    return 1;
  }
}

extern "C" int32_t scoop_window_shortcut_equal(const uint8_t *left,
                                               int64_t leftSize,
                                               const uint8_t *right,
                                               int64_t rightSize) {
  if (leftSize < 0 || rightSize < 0 || leftSize > INT_MAX ||
      rightSize > INT_MAX)
    return -1;
  try {
    auto convert = [](const uint8_t *bytes, int32_t size, UErrorCode &error) {
      int32_t length = 0;
      swh_unicode().fromUtf8(nullptr, 0, &length,
                             reinterpret_cast<const char *>(bytes), size,
                             &error);
      if (error != U_BUFFER_OVERFLOW_ERROR && U_FAILURE(error))
        return std::u16string{};
      error = U_ZERO_ERROR;
      std::u16string result(static_cast<size_t>(length), u'\0');
      swh_unicode().fromUtf8(reinterpret_cast<UChar *>(result.data()), length,
                             nullptr, reinterpret_cast<const char *>(bytes),
                             size, &error);
      return result;
    };
    UErrorCode error = U_ZERO_ERROR;
    auto a = convert(left, static_cast<int32_t>(leftSize), error);
    if (U_FAILURE(error))
      return -1;
    auto b = convert(right, static_cast<int32_t>(rightSize), error);
    if (U_FAILURE(error))
      return -1;
    auto result =
        swh_unicode().compare(reinterpret_cast<const UChar *>(a.data()),
                              static_cast<int32_t>(a.size()),
                              reinterpret_cast<const UChar *>(b.data()),
                              static_cast<int32_t>(b.size()), 0, &error);
    return U_FAILURE(error) ? -1 : result == 0;
  } catch (...) {
    return -1;
  }
}
