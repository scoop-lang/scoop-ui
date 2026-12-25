#include "../backdrop.h"
#include "window.h"
#include <gdk/x11/gdkx.h>

static void x11_state(SWWindow *window, bool enabled, const char *name) {
  Display *display = gdk_x11_display_get_xdisplay(window->application->display);
  XEvent event = {0};
  event.xclient.type = ClientMessage;
  event.xclient.window = gdk_x11_surface_get_xid(sw_surface(window));
  event.xclient.message_type = XInternAtom(display, "_NET_WM_STATE", False);
  event.xclient.format = 32;
  event.xclient.data.l[0] = enabled ? 1 : 0;
  event.xclient.data.l[1] = XInternAtom(display, name, False);
  event.xclient.data.l[3] = 1;
  XSendEvent(display, DefaultRootWindow(display), False,
             SubstructureRedirectMask | SubstructureNotifyMask, &event);
  XFlush(display);
}
// GTK4 exposes a minimum but no maximum size or step on GtkWindow. Correct
// normal interactive allocations once outside GTK layout. A compositor can
// still impose a different allocation (notably tiled and fullscreen windows).
static int constrained(double value, double min, double max, double step) {
  double low = MAX(1, ceil(min)), high = max < 0 ? INT_MAX : floor(max);
  if (step > 1) {
    double base = ceil(min);
    double n = round((value - base) / step);
    value = round(base + MIN(n, floor((high - base) / step)) * step);
  }
  return (int)CLAMP(value, low, high);
}

static gboolean correct_size(gpointer data) {
  SWWindow *window = data;
  window->size_idle = 0;
  if (!window->configured || window->destroying || window->snapshot.maximized ||
      window->snapshot.fullscreen ||
      (window->frame_state & GDK_TOPLEVEL_STATE_TILED))
    return G_SOURCE_REMOVE;
  SWSnapshot size = window->snapshot;
  // Programmatic requests are not interactive resizes.
  bool snap =
      window->resizable && (size.width != ceil(window->requested_width) ||
                            size.height != ceil(window->requested_height));
  int width = constrained(size.width, window->min_width, window->max_width,
                          snap ? window->increment_width : 1);
  int height = constrained(size.height, window->min_height, window->max_height,
                           snap ? window->increment_height : 1);
  if (size.width == width && size.height == height) {
    window->last_correction_width = window->last_correction_height = 0;
  } else if (window->last_correction_width != width ||
             window->last_correction_height != height) {
    window->last_correction_width = width;
    window->last_correction_height = height;
    int64_t error = sw_request_size(window, width, height);
    if (error)
      sw_fail(window->application, error);
  }
  return G_SOURCE_REMOVE;
}

void sw_check_size(SWWindow *window) {
  if (!window->size_idle && window->configured && !window->destroying &&
      (window->max_width >= 0 || window->max_height >= 0 ||
       window->min_width > 0 || window->min_height > 0 ||
       window->increment_width > 1 || window->increment_height > 1))
    window->size_idle = g_idle_add(correct_size, window);
}

int64_t scoop_window_constraints(SWWindow *window, double min_width,
                                 double min_height, double max_width,
                                 double max_height) {
  if (min_width > INT_MAX || min_height > INT_MAX || max_width > INT_MAX ||
      max_height > INT_MAX)
    return EOVERFLOW;
  if ((max_width >= 0 && floor(max_width) < MAX(1, ceil(min_width))) ||
      (max_height >= 0 && floor(max_height) < MAX(1, ceil(min_height))))
    return -1;
  window->min_width = min_width;
  window->min_height = min_height;
  window->max_width = max_width;
  window->max_height = max_height;
  window->last_correction_width = window->last_correction_height = 0;
  gtk_widget_queue_resize(window->view);
  if (!window->configured)
    return sw_request_size(
        window, constrained(window->requested_width, min_width, max_width, 1),
        constrained(window->requested_height, min_height, max_height, 1));
  sw_check_size(window);
  return 0;
}

int64_t scoop_window_resize_increments(SWWindow *window, double width,
                                       double height) {
  if (width > INT_MAX || height > INT_MAX)
    return EOVERFLOW;
  if (width < 1 || height < 1)
    return -1;
  window->increment_width = width;
  window->increment_height = height;
  window->last_correction_width = window->last_correction_height = 0;
  return 0;
}
int64_t scoop_window_resizable(SWWindow *window, int32_t value) {
  if (window->resizable == (value != 0))
    return 0;
  window->resizable = value != 0;
  gtk_window_set_resizable(GTK_WINDOW(window->window), window->resizable);
  gtk_widget_queue_resize(window->view);
  sw_emit(window, 17);
  return 0;
}
void sw_update_buttons(SWWindow *window) {
  if (window->close_button && window->minimize_button &&
      window->maximize_button) {
    adw_header_bar_set_decoration_layout(ADW_HEADER_BAR(window->header), NULL);
    return;
  }
  char *layout = NULL;
  g_object_get(gtk_widget_get_settings(window->window), "gtk-decoration-layout",
               &layout, NULL);
  gchar **sides =
      g_strsplit(layout ? layout : ":minimize,maximize,close", ":", 2);
  GString *filtered = g_string_new(NULL);
  for (unsigned side = 0; side < 2; ++side) {
    if (side)
      g_string_append_c(filtered, ':');
    gchar **buttons = g_strsplit(sides[side] ? sides[side] : "", ",", -1);
    bool first = true;
    for (char **button = buttons; *button; ++button) {
      if ((!strcmp(*button, "close") && !window->close_button) ||
          (!strcmp(*button, "minimize") && !window->minimize_button) ||
          (!strcmp(*button, "maximize") && !window->maximize_button) ||
          !**button)
        continue;
      if (!first)
        g_string_append_c(filtered, ',');
      g_string_append(filtered, *button);
      first = false;
    }
    g_strfreev(buttons);
    if (!sides[side])
      break;
  }
  adw_header_bar_set_decoration_layout(ADW_HEADER_BAR(window->header),
                                       filtered->str);
  g_string_free(filtered, TRUE);
  g_strfreev(sides);
  g_free(layout);
}
int64_t scoop_window_buttons(SWWindow *window, int32_t close, int32_t minimize,
                             int32_t maximize) {
  bool changed = window->close_button != (close != 0) ||
                 window->minimize_button != (minimize != 0) ||
                 window->maximize_button != (maximize != 0);
  window->close_button = close != 0;
  window->minimize_button = minimize != 0;
  window->maximize_button = maximize != 0;
  gtk_window_set_deletable(GTK_WINDOW(window->window), window->close_button);
  sw_update_buttons(window);
  if (changed)
    sw_emit(window, 17);
  return 0;
}
int64_t scoop_window_level(SWWindow *window, int32_t value) {
  if (window->application->kind != SW_X11)
    return value ? -1 : 0;
  x11_state(window, value > 0, "_NET_WM_STATE_ABOVE");
  x11_state(window, value < 0, "_NET_WM_STATE_BELOW");
  return 0;
}
int64_t scoop_window_minimized(SWWindow *window, int32_t value) {
  if (!value && window->application->kind == SW_WAYLAND)
    return -1;
  if (value && !(sw_toplevel_caps(window) & SW_CAP_MINIMIZE))
    return -1;
  if (value)
    gtk_window_minimize(GTK_WINDOW(window->window));
  else
    gtk_window_unminimize(GTK_WINDOW(window->window));
  return 0;
}
int64_t scoop_window_maximized(SWWindow *window, int32_t value) {
  if (value && !(sw_toplevel_caps(window) & SW_CAP_MAXIMIZE))
    return -1;
  if (value)
    gtk_window_maximize(GTK_WINDOW(window->window));
  else
    gtk_window_unmaximize(GTK_WINDOW(window->window));
  return 0;
}
int64_t scoop_window_fullscreen(SWWindow *window, int32_t value) {
  if (!gtk_widget_get_visible(window->window) || window->snapshot.minimized)
    return value || window->snapshot.fullscreen ? -4 : 0;
  if (value && !(sw_toplevel_caps(window) & SW_CAP_FULLSCREEN))
    return -1;
  if (value)
    gtk_window_fullscreen(GTK_WINDOW(window->window));
  else
    gtk_window_unfullscreen(GTK_WINDOW(window->window));
  return 0;
}
// StyleManager is shared by the display. Override only the public Adwaita
// color variables of this window, never the application's color scheme.
static bool scoped_theme_supported(void) {
  return !gtk_check_version(4, 16, 0) && adw_get_minor_version() >= 6;
}

int64_t scoop_window_theme(SWWindow *window, int32_t value) {
  if (value == window->theme)
    return 0;
  if (value >= 0 && !scoped_theme_supported())
    return -1;
  window->theme = value;
  gtk_widget_remove_css_class(window->window, "scoop-light");
  gtk_widget_remove_css_class(window->window, "scoop-dark");
  if (value >= 0)
    gtk_widget_add_css_class(window->window,
                             value ? "scoop-dark" : "scoop-light");
  int dark = value < 0
                 ? adw_style_manager_get_dark(adw_style_manager_get_default())
                 : value;
  if (window->snapshot.dark != dark) {
    window->snapshot.dark = dark;
    sw_emit(window, 6);
  }
  return 0;
}

static void install_themes(GdkDisplay *display) {
  if (!scoped_theme_supported())
    return;
  GtkCssProvider *provider = gtk_css_provider_new();
  gtk_css_provider_load_from_string(
      provider, ".scoop-window.scoop-dark {"
                " --window-bg-color: #242424; --window-fg-color: #fff;"
                " --headerbar-bg-color: #303030; --view-bg-color: #1e1e1e;"
                " --popover-bg-color: #383838; }"
                ".scoop-window.scoop-light {"
                " --window-bg-color: #fafafa; --window-fg-color: #202020;"
                " --headerbar-bg-color: #fff; --view-bg-color: #fff;"
                " --popover-bg-color: #fff; }"
                ".scoop-window.scoop-dark, .scoop-window.scoop-light {"
                " --headerbar-backdrop-color: var(--window-bg-color);"
                " --headerbar-fg-color: var(--window-fg-color);"
                " --headerbar-border-color: var(--window-fg-color);"
                " --view-fg-color: var(--window-fg-color);"
                " --popover-fg-color: var(--window-fg-color);"
                " color: var(--window-fg-color); }");
  gtk_style_context_add_provider_for_display(
      display, GTK_STYLE_PROVIDER(provider),
      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref(provider);
}
int64_t sw_transparency(SWWindow *window, bool transparent) {
  GdkDisplay *display = window->application->display;
  if (!g_object_get_data(G_OBJECT(display), "scoop-window-css")) {
    install_themes(display);
    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_string(
        provider,
        ".scoop-window.scoop-transparent, "
        ".scoop-window.scoop-transparent contents, "
        ".scoop-window.scoop-transparent toolbarview, "
        ".scoop-window.scoop-transparent scoopcontent "
        "{ background: transparent; }"
        ".scoop-window.scoop-client, .scoop-window.scoop-client contents, "
        ".scoop-window.fullscreen, .scoop-window.fullscreen contents "
        "{ border-radius: 0; border: 0 solid transparent; padding: 0; "
        "box-shadow: none; outline: none; }"
        ".scoop-window.scoop-client-outline { outline: none; }"
        ".scoop-window.scoop-no-shadow { box-shadow: none; }");
    gtk_style_context_add_provider_for_display(
        window->application->display, GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
    g_object_set_data(G_OBJECT(display), "scoop-window-css",
                      GINT_TO_POINTER(1));
  }
  if (transparent)
    gtk_widget_add_css_class(window->window, "scoop-transparent");
  else
    gtk_widget_remove_css_class(window->window, "scoop-transparent");
  return 0;
}
int64_t scoop_window_transparent(SWWindow *window, int32_t value) {
  if (value && window->application->kind == SW_X11 &&
      !gdk_display_is_composited(window->application->display))
    return -1;
  window->transparent = value != 0;
  return sw_transparency(window, window->transparent);
}
SWBackdropCapabilities scoop_window_backdrop_capabilities(SWWindow *window) {
  return (SWBackdropCapabilities){-1, 0};
}

int64_t scoop_window_blur(SWWindow *window, int32_t value) {
  return value ? -1 : 0;
}
int64_t scoop_window_content_protection(SWWindow *window, int32_t value) {
  return value ? -1 : 0;
}
int64_t scoop_window_attention(SWWindow *window, int32_t value) {
  if (window->application->kind != SW_X11)
    return value < 0 ? 0 : -1;
  gdk_x11_surface_set_urgency_hint(sw_surface(window), value >= 0);
  return 0;
}
