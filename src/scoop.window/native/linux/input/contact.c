#include "../window.h"
#include "position.h"
#include <math.h>

static void enqueue_contact(SWWindow *window, SWContactData data,
                            GdkEvent *native) {
  SWEvent *event = sw_event(window, SWContact);
  if (event) {
    event->contact = data;
    if (native && data.phase != SWContactCancelled)
      event->native_input = gdk_event_ref(native);
    sw_enqueue(window->application, event);
  }
}

static void cancel_contact(SWWindow *window, SWContactEntry *entry,
                           int reason) {
  SWContactData data = entry->data;
  sw_contact_remove(&window->input.contacts, entry);
  data.phase = SWContactCancelled;
  data.cancel_reason = reason;
  enqueue_contact(window, data, NULL);
}

void sw_cancel_contacts(SWWindow *window, int reason) {
  while (window->input.contacts)
    cancel_contact(window, window->input.contacts, reason);
}

bool sw_emulated_pointer(GtkEventController *controller) {
  GdkEvent *event = gtk_event_controller_get_current_event(controller);
  if (!event)
    return false;
  GdkEventType type = gdk_event_get_event_type(event);
  return type == GDK_TOUCH_BEGIN || type == GDK_TOUCH_UPDATE ||
         type == GDK_TOUCH_END || type == GDK_TOUCH_CANCEL ||
         gdk_event_get_pointer_emulated(event);
}

static gboolean contact_event(GtkEventControllerLegacy *controller,
                              GdkEvent *event, gpointer user_data) {
  (void)controller;
  SWWindow *window = user_data;
  GdkEventType type = gdk_event_get_event_type(event);
  if (type == GDK_TOUCHPAD_PINCH || type == GDK_TOUCHPAD_SWIPE)
    return window->input_blocked || window->ignore_mouse ||
           sw_touchpad_event(window, event);
  if (type == GDK_GRAB_BROKEN) {
    sw_cancel_gestures(window);
    sw_cancel_contacts(window, SWPointerCaptureLost);
    return FALSE;
  }
  bool touch = type == GDK_TOUCH_BEGIN || type == GDK_TOUCH_UPDATE ||
               type == GDK_TOUCH_END || type == GDK_TOUCH_CANCEL;
  GdkDeviceTool *tool = gdk_event_get_device_tool(event);
  if (!touch &&
      (!tool || (type != GDK_BUTTON_PRESS && type != GDK_BUTTON_RELEASE &&
                 type != GDK_MOTION_NOTIFY)))
    return FALSE;
  if (!touch && type != GDK_MOTION_NOTIFY &&
      gdk_button_event_get_button(event) != 1)
    return FALSE;
  if (window->input_blocked)
    return TRUE;
  int64_t id =
      (int64_t)(uintptr_t)(touch ? (void *)gdk_event_get_event_sequence(event)
                                 : (void *)tool);
  SWContactEntry *entry = sw_contact_find(window->input.contacts, id);
  if (type == GDK_TOUCH_CANCEL) {
    if (entry)
      cancel_contact(window, entry, SWPointerCaptureLost);
    return TRUE;
  }
  bool began = type == GDK_TOUCH_BEGIN || type == GDK_BUTTON_PRESS;
  bool ended = type == GDK_TOUCH_END || type == GDK_BUTTON_RELEASE;
  if (began && entry) {
    cancel_contact(window, entry, SWPointerCaptureLost);
    entry = NULL;
  }
  bool hover = !touch && type == GDK_MOTION_NOTIFY && !entry &&
               !(gdk_event_get_modifier_state(event) & GDK_BUTTON1_MASK);
  if (!began && !entry && !hover)
    return TRUE;
  double x, y;
  if (!sw_input_position(window->view, event, &x, &y)) {
    if (entry)
      cancel_contact(window, entry, SWPointerCaptureLost);
    return TRUE;
  }
  if (began && sw_frame_pointer(window, event, x, y, 1))
    return TRUE;
  if (began)
    gtk_widget_grab_focus(window->view);
  window->application->input.gdk_modifiers =
      gdk_event_get_modifier_state(event);
  double scale = window->snapshot.scale;
  GdkDevice *device = gdk_event_get_device(event);
  SWContactData data = {.id = id,
                        .device = (int64_t)(uintptr_t)device,
                        .modifiers = (int64_t)sw_modifiers(window->application),
                        .kind = touch ? SWContactTouch : SWContactPen,
                        .phase = began   ? SWContactBegan
                                 : ended ? SWContactEnded
                                         : SWContactMoved,
                        .has_device = device != NULL,
                        .x = x,
                        .y = y,
                        .physical_x = x * scale,
                        .physical_y = y * scale,
                        .scale = scale};
  // GTK supplies normalized tablet axes. A motion without a pen-down
  // sequence is a hover sample, never a fake contact or mouse movement.
  if (tool && !touch) {
    double tilt;
    data.pen_flags = 4;
    if (gdk_device_tool_get_tool_type(tool) == GDK_DEVICE_TOOL_TYPE_ERASER)
      data.pen_flags |= 8;
    if (gdk_event_get_axis(event, GDK_AXIS_XTILT, &tilt) && isfinite(tilt) &&
        fabs(tilt) <= 1) {
      data.pen_flags |= 1;
      data.tilt_x = tilt * 90;
    }
    if (gdk_event_get_axis(event, GDK_AXIS_YTILT, &tilt) && isfinite(tilt) &&
        fabs(tilt) <= 1) {
      data.pen_flags |= 2;
      data.tilt_y = tilt * 90;
    }
    if (hover) {
      SWEvent *sample = sw_event(window, SWPenHover);
      if (sample) {
        sample->contact = data;
        sw_enqueue(window->application, sample);
      }
      return TRUE;
    }
  }
  double pressure;
  if (gdk_event_get_axis(event, GDK_AXIS_PRESSURE, &pressure) &&
      isfinite(pressure) && pressure >= 0 && pressure <= 1) {
    data.has_pressure = true;
    data.pressure = pressure;
  }
  if (began) {
    entry = sw_contact_add(&window->input.contacts, data);
    if (!entry) {
      sw_fail(window->application, ENOMEM);
      return TRUE;
    }
  } else
    entry->data = data;
  if (ended)
    sw_contact_remove(&window->input.contacts, entry);
  enqueue_contact(window, data, event);
  return TRUE;
}

void sw_contact_install(SWWindow *window) {
  // UI recognition needs each raw sequence; GTK gesture recognizers would
  // choose winners before Surface can route and claim the contacts.
  GtkEventController *controller = gtk_event_controller_legacy_new();
  gtk_event_controller_set_propagation_phase(controller, GTK_PHASE_CAPTURE);
  g_signal_connect(controller, "event", G_CALLBACK(contact_event), window);
  gtk_widget_add_controller(window->view, controller);
}

int32_t scoop_window_device_mask(SWWindow *window) {
  GdkDisplay *display = gtk_widget_get_display(window->view);
  GdkSeat *seat = gdk_display_get_default_seat(display);
  if (!seat)
    return -1;
  GdkSeatCapabilities caps = gdk_seat_get_capabilities(seat);
  return ((caps & GDK_SEAT_CAPABILITY_KEYBOARD) ? 1 : 0) |
         ((caps & GDK_SEAT_CAPABILITY_POINTER) ? 2 : 0) |
         ((caps & GDK_SEAT_CAPABILITY_TOUCH) ? 4 : 0) |
         ((caps & GDK_SEAT_CAPABILITY_TABLET_STYLUS) ? 16 : 0);
}
