#include "../window.h"
#include "position.h"

static void emit_gesture(SWWindow *window, SWGestureData value) {
  SWEvent *event = sw_event(window, SWGesture);
  if (event) {
    event->gesture = value;
    sw_enqueue(window->application, event);
  }
}

static void pinch(SWWindow *window, SWGestureData value, double zoom,
                  double radians) {
  value.kind = SWGestureMagnify;
  value.delta_x = zoom;
  emit_gesture(window, value);
  value.kind = SWGestureRotate;
  value.delta_x = radians;
  emit_gesture(window, value);
}

void sw_cancel_gestures(SWWindow *window) {
  SWInputState *input = &window->input;
  input->swipe.active = false;
  if (!input->pinch.active)
    return;
  input->pinch.active = false;
  input->pinch.latest.phase = SWGestureCancelled;
  pinch(window, input->pinch.latest, 0, 0);
}

bool sw_touchpad_event(SWWindow *window, GdkEvent *event) {
  SWInputState *input = &window->input;
  bool swipe = gdk_event_get_event_type(event) == GDK_TOUCHPAD_SWIPE;
  SWGestureSequence *sequence = swipe ? &input->swipe : &input->pinch;
  GdkTouchpadGesturePhase phase = gdk_touchpad_event_get_gesture_phase(event);
  if (phase == GDK_TOUCHPAD_GESTURE_PHASE_BEGIN) {
    sw_cancel_gestures(window);
    sequence->active = true;
    sequence->latest = (SWGestureData){0};
    input->pinch_scale = 1;
  }
  if (!sequence->active)
    return true;
  SWGestureData value = sequence->latest;
  if (phase == GDK_TOUCHPAD_GESTURE_PHASE_CANCEL ||
      !sw_input_position(window->view, event, &value.x, &value.y)) {
    sw_cancel_gestures(window);
    return true;
  }
  value.scale = window->snapshot.scale;
  value.physical_x = value.x * value.scale;
  value.physical_y = value.y * value.scale;
  window->application->input.gdk_modifiers =
      gdk_event_get_modifier_state(event);
  value.modifiers = (int64_t)sw_modifiers(window->application);
  bool ended = phase == GDK_TOUCHPAD_GESTURE_PHASE_END;
  if (swipe) {
    // The public Swipe event reports one direction, never raw trackpad pixels.
    double dx, dy;
    gdk_touchpad_event_get_deltas(event, &dx, &dy);
    value.delta_x += dx;
    value.delta_y += dy;
    if (ended) {
      double length = hypot(value.delta_x, value.delta_y);
      if (isfinite(length) && length > 0) {
        value.kind = SWGestureSwipe;
        value.delta_x /= length;
        value.delta_y /= length;
        emit_gesture(window, value);
      }
    }
  } else {
    // GDK scale is cumulative, angle is already an incremental clockwise delta.
    bool update = phase == GDK_TOUCHPAD_GESTURE_PHASE_UPDATE;
    double scale =
        update ? gdk_touchpad_event_get_pinch_scale(event) : input->pinch_scale;
    double zoom = scale / input->pinch_scale - 1;
    double angle = update ? gdk_touchpad_event_get_pinch_angle_delta(event) : 0;
    if (!isfinite(zoom) || zoom <= -1 || !isfinite(angle)) {
      sw_cancel_gestures(window);
      return true;
    }
    input->pinch_scale = scale;
    value.phase = ended    ? SWGestureEnded
                  : update ? SWGestureChanged
                           : SWGestureBegan;
    pinch(window, value, zoom, angle);
  }
  sequence->latest = value;
  sequence->active = !ended;
  return true;
}
