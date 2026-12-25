#include "window.h"

// GdkToplevel:capabilities arrived in 4.20. Querying the flags property
// avoids a link-time dependency when targeting GTK 4.18.
guint sw_toplevel_caps(SWWindow *window) {
  GdkSurface *surface = sw_surface(window);
  guint caps =
      SW_CAP_MENU | SW_CAP_MINIMIZE | SW_CAP_MAXIMIZE | SW_CAP_FULLSCREEN;
  if (window->configured && surface &&
      g_object_class_find_property(G_OBJECT_GET_CLASS(surface), "capabilities"))
    g_object_get(surface, "capabilities", &caps, NULL);
  return caps;
}

static const GdkToplevelState tiled[] = {
    GDK_TOPLEVEL_STATE_LEFT_TILED, GDK_TOPLEVEL_STATE_RIGHT_TILED,
    GDK_TOPLEVEL_STATE_TOP_TILED, GDK_TOPLEVEL_STATE_BOTTOM_TILED};
static const GdkToplevelState resizable[] = {
    GDK_TOPLEVEL_STATE_LEFT_RESIZABLE, GDK_TOPLEVEL_STATE_RIGHT_RESIZABLE,
    GDK_TOPLEVEL_STATE_TOP_RESIZABLE, GDK_TOPLEVEL_STATE_BOTTOM_RESIZABLE};

static unsigned resize_edges(SWWindow *window, guint caps) {
  if (!window->resizable || window->snapshot.maximized ||
      window->snapshot.fullscreen)
    return 0;
  GdkToplevelState state = window->frame_state;
  if (!(caps & SW_CAP_EDGES) && !(state & GDK_TOPLEVEL_STATE_TILED))
    return 15;
  unsigned mask = 0;
  for (unsigned i = 0; i < 4; ++i)
    if (state & resizable[i])
      mask |= 1u << i;
  return mask;
}

bool sw_can_resize(SWWindow *window, int edge) {
  static const unsigned masks[] = {1, 2, 4, 8, 5, 6, 9, 10};
  return edge >= 0 && edge < 8 &&
         (resize_edges(window, sw_toplevel_caps(window)) & masks[edge]) ==
             masks[edge];
}

// Two bits per button in layout order, zero terminates a side.
typedef struct {
  int32_t tiled, resize, actions, leading, trailing;
} SWFrameState;

SWFrameState scoop_window_linux_frame_state(SWWindow *window) {
  guint caps = sw_toplevel_caps(window);
  SWFrameState result = {.resize = resize_edges(window, caps)};
  for (unsigned i = 0; i < 4; ++i)
    if (window->frame_state & tiled[i])
      result.tiled |= 1 << i;
  if (window->frame_state & GDK_TOPLEVEL_STATE_TILED)
    result.actions |= 1;
  if (window->frame_state & GDK_TOPLEVEL_STATE_SUSPENDED)
    result.actions |= 2;
  if (caps & SW_CAP_MENU)
    result.actions |= 4;
  if (caps & SW_CAP_FULLSCREEN)
    result.actions |= 8;
  bool enabled[] = {
      window->close_button, window->minimize_button && (caps & SW_CAP_MINIMIZE),
      window->maximize_button && window->resizable && (caps & SW_CAP_MAXIMIZE)};
  for (unsigned i = 0; i < 3; ++i)
    if (enabled[i])
      result.actions |= 16 << i;

  char *layout = NULL;
  g_object_get(gtk_widget_get_settings(window->window), "gtk-decoration-layout",
               &layout, NULL);
  const char *names[] = {"close", "minimize", "maximize"};
  char **sides =
      g_strsplit(layout ? layout : ":minimize,maximize,close", ":", 2);
  for (unsigned side = 0; side < 2 && sides[side]; ++side) {
    char **buttons = g_strsplit(sides[side], ",", -1);
    int32_t *order = side ? &result.trailing : &result.leading;
    int shift = 0;
    for (char **p = buttons; *p; ++p)
      for (int i = 0; i < 3; ++i)
        if (enabled[i] && !strcmp(*p, names[i])) {
          *order |= (i + 1) << shift;
          shift += 2;
          enabled[i] = false;
        }
    g_strfreev(buttons);
  }
  g_strfreev(sides);
  g_free(layout);
  return result;
}

void sw_titlebar_gesture(SWWindow *window, GdkEvent *event,
                         GdkTitlebarGesture gesture) {
  GdkToplevel *top = GDK_TOPLEVEL(sw_surface(window));
  if (gdk_toplevel_titlebar_gesture(top, gesture))
    return;
  const char *property = gesture == GDK_TITLEBAR_GESTURE_DOUBLE_CLICK
                             ? "gtk-titlebar-double-click"
                         : gesture == GDK_TITLEBAR_GESTURE_MIDDLE_CLICK
                             ? "gtk-titlebar-middle-click"
                             : "gtk-titlebar-right-click";
  char *action = NULL;
  g_object_get(gtk_widget_get_settings(window->window), property, &action,
               NULL);
  guint caps = sw_toplevel_caps(window);
  if (!g_strcmp0(action, "toggle-maximize") && window->resizable &&
      window->maximize_button && (caps & SW_CAP_MAXIMIZE)) {
    if (window->snapshot.maximized)
      gtk_window_unmaximize(GTK_WINDOW(window->window));
    else
      gtk_window_maximize(GTK_WINDOW(window->window));
  } else if (!g_strcmp0(action, "minimize") && window->minimize_button &&
             (caps & SW_CAP_MINIMIZE)) {
    gtk_window_minimize(GTK_WINDOW(window->window));
  } else if (!g_strcmp0(action, "menu") && (caps & SW_CAP_MENU)) {
    gdk_toplevel_show_window_menu(top, event);
  } else if (!g_strcmp0(action, "lower")) {
    gdk_toplevel_lower(top);
  }
  g_free(action);
}
