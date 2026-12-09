#include "unicode.h"
#include "window.h"
#include <climits>
#include <cmath>

namespace {
void contact(SWHWindow *window, const SWContactData &value) {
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
} // namespace
void swh_cancel_contacts(SWHWindow *window, int32_t reason) {
  for (auto &[id, value] : window->contacts) {
    value.phase = SWContactCancelled;
    value.cancel_reason = reason;
    contact(window, value);
  }
  window->contacts.clear();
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
    if (input.type == OH_NATIVEXCOMPONENT_CANCEL) {
      swh_cancel_contacts(window, SWPointerSystemOperation);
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
                                                       &tool) &&
            tool == OH_NATIVEXCOMPONENT_TOOL_TYPE_PEN)
          value.kind = SWContactPen;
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
