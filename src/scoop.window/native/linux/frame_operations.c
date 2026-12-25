#include "input/delivery.h"
#include "window.h"

typedef struct {
  SWWindow *window;
  GdkEvent *event;
  int32_t kind, edge;
} SWFrameOperation;

SWResult scoop_window_system_operation_prepare(SWWindow *window,
                                               SWNativeInput *input,
                                               int32_t kind, int32_t edge) {
  GdkEvent *event = input->event;
  bool touch = gdk_event_get_event_type(event) == GDK_TOUCH_BEGIN;
  if (kind == 2 && !(sw_toplevel_caps(window) & SW_CAP_MENU))
    return (SWResult){NULL, -1};
  if (input->window != window->identity ||
      gdk_event_get_surface(event) != sw_surface(window) ||
      (!touch && gdk_event_get_event_type(event) != GDK_BUTTON_PRESS) ||
      !gdk_event_get_device(event) || window->ignore_mouse ||
      (kind < 2 && !touch && gdk_button_event_get_button(event) != 1) ||
      (kind == 1 && !sw_can_resize(window, edge)) ||
      (kind == 3 && (touch || edge < 1 || edge > 3)))
    return (SWResult){NULL, -4};
  SWFrameOperation *operation = malloc(sizeof(*operation));
  if (!operation)
    return (SWResult){NULL, ENOMEM};
  *operation = (SWFrameOperation){window, gdk_event_ref(event), kind, edge};
  sw_cancel_contacts(window, SWPointerSystemOperation);
  window->input.pressed_buttons = 0;
  return (SWResult){operation, 0};
}

int64_t scoop_window_system_operation_run(SWFrameOperation *operation) {
  GdkToplevel *toplevel = GDK_TOPLEVEL(sw_surface(operation->window));
  GdkEvent *event = operation->event;
  if (operation->kind == 3) {
    sw_titlebar_gesture(operation->window, event, operation->edge);
    return 0;
  }
  if (operation->kind == 2) {
    // The WM may decline the request; Requested never promises that a menu
    // appeared.
    gdk_toplevel_show_window_menu(toplevel, event);
    return 0;
  }
  int button = gdk_event_get_event_type(event) == GDK_TOUCH_BEGIN
                   ? 1
                   : (int)gdk_button_event_get_button(event);
  double x, y;
  gdk_event_get_position(event, &x, &y);
  if (operation->kind == 0)
    gdk_toplevel_begin_move(toplevel, gdk_event_get_device(event), button, x, y,
                            gdk_event_get_time(event));
  else {
    const GdkSurfaceEdge edges[] = {
        GDK_SURFACE_EDGE_WEST,       GDK_SURFACE_EDGE_EAST,
        GDK_SURFACE_EDGE_NORTH,      GDK_SURFACE_EDGE_SOUTH,
        GDK_SURFACE_EDGE_NORTH_WEST, GDK_SURFACE_EDGE_NORTH_EAST,
        GDK_SURFACE_EDGE_SOUTH_WEST, GDK_SURFACE_EDGE_SOUTH_EAST};
    gdk_toplevel_begin_resize(toplevel, edges[operation->edge],
                              gdk_event_get_device(event), button, x, y,
                              gdk_event_get_time(event));
  }
  return 0;
}

void scoop_window_system_operation_release(SWFrameOperation *operation) {
  gdk_event_unref(operation->event);
  free(operation);
}
