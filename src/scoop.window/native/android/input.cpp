#include "window.h"
#include <algorithm>
#include <cmath>

namespace android_scene {
void Window::cancel(int reason) {
  for (auto &[identifier, value] : contacts) {
    value.phase = SWContactCancelled;
    value.cancel_reason = reason;
    emit(SWContact).contact = value;
  }
  contacts.clear();
  for (auto &[code, key] : keys) {
    auto &event = emit(SWKeyboard);
    event.key = key.data;
    event.key.pressed = event.key.repeat = 0;
    event.key.synthetic = 1;
    event.text = std::move(key.text);
  }
  keys.clear();
  if (modifiers) {
    modifiers = 0;
    emit(11).key.modifiers = 0;
  }
}

void Window::contact(const Input &input) {
  if (input.a == SWContactCancelled) {
    for (auto &[identifier, value] : contacts) {
      value.phase = SWContactCancelled;
      value.cancel_reason = SWPointerSystemOperation;
      emit(SWContact).contact = value;
    }
    contacts.clear();
    return;
  }
  if (!snapshot().focused || input.a < SWContactBegan ||
      input.a > SWContactEnded)
    return;
  auto found = contacts.find(input.b);
  SWContactData value{};
  if (input.a == SWContactBegan) {
    if (found != contacts.end()) {
      auto old = found->second;
      old.phase = SWContactCancelled;
      old.cancel_reason = SWPointerSystemOperation;
      emit(SWContact).contact = old;
    }
    if (nextContact == INT64_MAX)
      failure("contact identity exhausted");
    value.id = nextContact++;
    value.kind = input.c ? SWContactPen : SWContactTouch;
  } else {
    if (found == contacts.end())
      return;
    value = found->second;
  }
  value.phase = input.a;
  value.has_device = true;
  value.device = input.d;
  value.has_frame = input.w != 0;
  value.frame_id = static_cast<int64_t>(input.w);
  if (input.c)
    value.pen_flags = 4 | (input.c == 2 ? 8 : 0);
  value.modifiers = modifiers;
  value.scale = scale;
  value.physical_x = input.x;
  value.physical_y = input.y;
  value.x = input.x / scale;
  value.y = input.y / scale;
  value.has_pressure = value.kind == SWContactPen && std::isfinite(input.z);
  value.pressure = value.has_pressure ? std::clamp(input.z, 0., 1.) : 0.;
  emit(SWContact).contact = value;
  if (input.a == SWContactEnded)
    contacts.erase(input.b);
  else
    contacts[input.b] = value;
}

void Window::key(const Input &input, const uint8_t *bytes, int64_t length) {
  if (!snapshot().focused)
    return;
  if (modifiers != input.c) {
    modifiers = input.c;
    emit(11).key.modifiers = modifiers;
  }
  auto found = keys.find(input.a);
  if (!input.b && found == keys.end())
    return;
  Key key = found == keys.end() ? Key{} : found->second;
  key.data.logical_code = key.data.physical_code = input.a;
  key.data.modifiers = modifiers;
  key.data.pressed = input.b;
  key.data.repeat = input.b && (input.d || found != keys.end());
  if (bytes)
    key.text.assign(reinterpret_cast<const char *>(bytes), length);
  auto &event = emit(SWKeyboard);
  event.key = key.data;
  event.text = key.text;
  if (input.b)
    keys[input.a] = std::move(key);
  else
    keys.erase(found);
}
void Window::keyboardChanged(const Input &input) {
  Keyboard state{1, 0, 0, 0, 0};
  if (input.a)
    state = {3, input.x / scale, input.y / scale, input.z / scale,
             input.w / scale};
  if (state.state == keyboard.state && state.x == keyboard.x &&
      state.y == keyboard.y && state.width == keyboard.width &&
      state.height == keyboard.height)
    return;
  keyboard = state;
  auto &data = emit(22).data;
  data.flags = state.state;
  data.x = state.x;
  data.y = state.y;
  data.z = state.width;
  data.w = state.height;
}
} // namespace android_scene

extern "C" int32_t scoop_window_device_mask(android_scene::Window *window) {
  auto method = window->method("inputDevices", "()I");
  if (!method)
    return -1;
  auto mask = window->env->CallIntMethod(window->view, method);
  return window->clearException() ? -1 : mask;
}
