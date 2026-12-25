#include "menu.h"
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <gdk/wayland/gdkwayland.h>
#include <gdk/x11/gdkx.h>

// The window owns this container; a renderer may attach one content widget.
// Native popup menus use separate GtkPopover surfaces parented to this widget.
typedef struct {
  GtkWidget parent;
  SWWindow *owner;
} SWContent;
typedef GtkWidgetClass SWContentClass;
static GtkAccessible *content_accessible_child(GtkAccessible *accessible) {
  SWWindow *window = ((SWContent *)accessible)->owner;
  if (window && window->accessibility_socket)
    return g_object_ref(window->accessibility_socket);
  GtkWidget *child = gtk_widget_get_first_child(GTK_WIDGET(accessible));
  return child ? g_object_ref(GTK_ACCESSIBLE(child)) : NULL;
}
static void content_accessible_init(GtkAccessibleInterface *iface) {
  iface->get_first_accessible_child = content_accessible_child;
}
G_DEFINE_TYPE_WITH_CODE(SWContent, sw_content, GTK_TYPE_WIDGET,
                        G_IMPLEMENT_INTERFACE(GTK_TYPE_ACCESSIBLE,
                                              content_accessible_init))

static void content_measure(GtkWidget *widget, GtkOrientation orientation,
                            int for_size, int *minimum, int *natural,
                            int *minimum_baseline, int *natural_baseline) {
  SWWindow *window = ((SWContent *)widget)->owner;
  *minimum =
      (int)ceil(orientation == GTK_ORIENTATION_HORIZONTAL ? window->min_width
                                                          : window->min_height);
  *natural = (int)ceil(orientation == GTK_ORIENTATION_HORIZONTAL
                           ? window->requested_width
                           : window->requested_height);
  if (!window->resizable)
    *minimum = *natural;
  *natural = MAX(*minimum, *natural);
  *minimum_baseline = *natural_baseline = -1;
}
static void content_allocate(GtkWidget *widget, int width, int height,
                             int baseline) {
  SWWindow *window = ((SWContent *)widget)->owner;
  if (window->destroying)
    return;
  if (width > 0 && height > 0)
    sw_set_geometry(window, width, height, gtk_widget_get_scale_factor(widget));
  for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
       child = gtk_widget_get_next_sibling(child)) {
    if (GTK_IS_POPOVER(child))
      gtk_popover_present(GTK_POPOVER(child));
    else
      gtk_widget_allocate(child, width, height, baseline, NULL);
  }
}
static void content_scale_changed(GtkWidget *widget, GParamSpec *pspec,
                                  gpointer data) {
  SWWindow *window = data;
  if (window->destroying || !window->configured)
    return;
  int width = gtk_widget_get_width(widget);
  int height = gtk_widget_get_height(widget);
  if (width > 0 && height > 0)
    sw_set_geometry(window, width, height, gtk_widget_get_scale_factor(widget));
  sw_accessibility_geometry(window);
}
static void content_snapshot(GtkWidget *widget, GtkSnapshot *snapshot) {
  for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
       child = gtk_widget_get_next_sibling(child))
    gtk_widget_snapshot_child(widget, child, snapshot);
}
static void content_dispose(GObject *object) {
  GtkWidget *child;
  while ((child = gtk_widget_get_first_child(GTK_WIDGET(object))))
    gtk_widget_unparent(child);
  G_OBJECT_CLASS(sw_content_parent_class)->dispose(object);
}
static void sw_content_class_init(SWContentClass *klass) {
  klass->measure = content_measure;
  klass->size_allocate = content_allocate;
  klass->snapshot = content_snapshot;
  G_OBJECT_CLASS(klass)->dispose = content_dispose;
  gtk_widget_class_set_css_name(klass, "scoopcontent");
}
static void sw_content_init(SWContent *content) {
  gtk_widget_set_focusable(GTK_WIDGET(content), TRUE);
  gtk_widget_set_hexpand(GTK_WIDGET(content), TRUE);
  gtk_widget_set_vexpand(GTK_WIDGET(content), TRUE);
  gtk_widget_set_overflow(GTK_WIDGET(content), GTK_OVERFLOW_HIDDEN);
}
GdkSurface *sw_surface(SWWindow *window) {
  return gtk_native_get_surface(GTK_NATIVE(window->window));
}
void sw_snapshot_update(SWWindow *window) {
  if (window->destroying)
    return;
  GdkSurface *surface = sw_surface(window);
  GdkToplevelState state =
      surface ? gdk_toplevel_get_state(GDK_TOPLEVEL(surface)) : 0;
  window->snapshot.visible =
      !window->hide_idle && gtk_widget_get_visible(window->window);
  window->snapshot.maximized = (state & GDK_TOPLEVEL_STATE_MAXIMIZED) != 0;
  window->snapshot.minimized = (state & GDK_TOPLEVEL_STATE_MINIMIZED) != 0;
  bool fullscreen = (state & GDK_TOPLEVEL_STATE_FULLSCREEN) != 0;
  GdkToplevelState frame_state =
      state &
      (GDK_TOPLEVEL_STATE_MAXIMIZED | GDK_TOPLEVEL_STATE_FULLSCREEN |
       GDK_TOPLEVEL_STATE_TILED | GDK_TOPLEVEL_STATE_SUSPENDED |
       GDK_TOPLEVEL_STATE_LEFT_TILED | GDK_TOPLEVEL_STATE_RIGHT_TILED |
       GDK_TOPLEVEL_STATE_TOP_TILED | GDK_TOPLEVEL_STATE_BOTTOM_TILED |
       GDK_TOPLEVEL_STATE_LEFT_RESIZABLE | GDK_TOPLEVEL_STATE_RIGHT_RESIZABLE |
       GDK_TOPLEVEL_STATE_TOP_RESIZABLE | GDK_TOPLEVEL_STATE_BOTTOM_RESIZABLE);
  bool frame_changed = window->frame_state != frame_state;
  window->frame_state = frame_state;
  if (window->snapshot.fullscreen != fullscreen) {
    window->snapshot.fullscreen = fullscreen;
    adw_toolbar_view_set_reveal_top_bars(ADW_TOOLBAR_VIEW(window->toolbar),
                                         !fullscreen);
    sw_frame_invalidate(window);
  } else if (frame_changed) {
    sw_emit(window, 17);
  }
  if (frame_changed)
    sw_check_size(window);
  bool occluded = !gtk_widget_get_mapped(window->window) ||
                  window->snapshot.minimized ||
                  (state & GDK_TOPLEVEL_STATE_SUSPENDED) != 0;
  if (window->snapshot.occluded != occluded) {
    window->snapshot.occluded = occluded;
    sw_emit(window, 5);
  }
  // A popup owns keyboard input while its toplevel remains active. Reporting
  // that handoff as focus loss would cancel the editor that opened the menu.
  bool focused = gtk_window_is_active(GTK_WINDOW(window->window)) ||
                 ((state & GDK_TOPLEVEL_STATE_FOCUSED) &&
                  sw_menu_tracking(window->window));
  sw_focus(window, focused);
  sw_desktop_bounds(window);
  sw_accessibility_geometry(window);
}
static void changed(GObject *object, GParamSpec *pspec, gpointer data) {
  sw_snapshot_update(data);
  if (!strcmp(pspec->name, "capabilities"))
    sw_emit(data, 17);
}
static void mapped(GtkWidget *widget, gpointer data) {
  SWWindow *window = data;
  sw_snapshot_update(window);
  if (gtk_widget_get_mapped(widget))
    gtk_widget_grab_focus(window->view);
}
static void layout(GdkSurface *surface, int width, int height, gpointer data) {
  sw_snapshot_update(data);
}
static gboolean close_requested(GtkWindow *native, gpointer data) {
  SWWindow *window = data;
  if (window->close_button && !window->input_blocked)
    sw_emit(window, 1);
  return TRUE;
}
static void unrealized(GtkWidget *widget, gpointer data) {
  SWWindow *window = data;
  sw_frame_detach(window);
  if (sw_surface(window))
    g_signal_handlers_disconnect_by_data(sw_surface(window), window);
  if (window->configured) {
    window->configured = false;
    window->bounding_region = false;
    sw_frame_invalidate(window);
  }
}
static void realized(GtkWidget *widget, gpointer data) {
  SWWindow *window = data;
  GdkSurface *surface = sw_surface(window);
  const char *id = window->application->application_id;
  if (id) {
    if (window->application->kind == SW_WAYLAND) {
      gdk_wayland_toplevel_set_application_id(GDK_TOPLEVEL(surface), id);
    } else {
      XClassHint hint = {(char *)id, (char *)id};
      XSetClassHint(gdk_x11_display_get_xdisplay(window->application->display),
                    gdk_x11_surface_get_xid(surface), &hint);
    }
  }
  sw_frame_attach(window);
  if (g_object_class_find_property(G_OBJECT_GET_CLASS(surface), "capabilities"))
    g_signal_connect(surface, "notify::capabilities", G_CALLBACK(changed),
                     window);
  g_signal_connect(surface, "notify::state", G_CALLBACK(changed), window);
  g_signal_connect(surface, "layout", G_CALLBACK(layout), window);
  if (window->tool && window->application->kind == SW_X11) {
    Display *display =
        gdk_x11_display_get_xdisplay(window->application->display);
    Atom type = XInternAtom(display, "_NET_WM_WINDOW_TYPE_UTILITY", False);
    XChangeProperty(display, gdk_x11_surface_get_xid(surface),
                    XInternAtom(display, "_NET_WM_WINDOW_TYPE", False), XA_ATOM,
                    32, PropModeReplace, (unsigned char *)&type, 1);
  }
}
void sw_theme_changed(AdwStyleManager *manager, GParamSpec *pspec,
                      gpointer data) {
  SWApplication *app = data;
  int dark = adw_style_manager_get_dark(manager);
  for (SWWindow *window = app->windows; window; window = window->next) {
    if (window->theme < 0 && window->snapshot.dark != dark) {
      window->snapshot.dark = dark;
      sw_emit(window, 6);
    }
  }
}
SWResult scoop_window_create(SWApplication *app, int64_t identity,
                             const uint8_t *title, int64_t length, double width,
                             double height, int32_t flags, SWWindow *parent,
                             int32_t role) {
  if (role && app->kind != SW_X11)
    return (SWResult){NULL, -1};
  if (app->error)
    return (SWResult){NULL, -3};
  if ((flags & 4) && app->kind == SW_X11 &&
      !gdk_display_is_composited(app->display))
    return (SWResult){NULL, -1};
  SWWindow *window = calloc(1, sizeof(*window));
  char *name = strndup((const char *)title, length);
  if (!window || !name) {
    free(window);
    free(name);
    return (SWResult){NULL, ENOMEM};
  }
  window->application = app;
  window->identity = identity;
  window->requested_width = width;
  window->requested_height = height;
  window->max_width = window->max_height = -1;
  window->increment_width = window->increment_height = 1;
  window->frame_mode = (flags & 1) ? 0 : (flags & 16) ? 3 : 2;
  window->require_input = (flags & 8) != 0;
  window->resizable = (flags & 2) != 0;
  window->transparent = (flags & 4) != 0;
  window->close_button = window->minimize_button = window->maximize_button =
      true;
  window->snapshot.scale = 1;
  window->snapshot.x = window->snapshot.y = NAN;
  window->snapshot.outer_width = window->snapshot.outer_height = NAN;
  window->theme = -1;
  window->snapshot.dark =
      adw_style_manager_get_dark(adw_style_manager_get_default());
  window->snapshot.occluded = true;
  window->document.revision = -1;
  window->window = adw_window_new();
  window->owning_window = parent;
  window->tool = role != 0;
  window->group = gtk_window_group_new();
  if (parent)
    gtk_window_set_transient_for(GTK_WINDOW(window->window),
                                 GTK_WINDOW(parent->window));
  gtk_window_group_add_window(window->group, GTK_WINDOW(window->window));
  gtk_window_set_title(GTK_WINDOW(window->window), name);
  free(name);
  gtk_window_set_resizable(GTK_WINDOW(window->window), window->resizable);
  gtk_widget_add_css_class(window->window, "scoop-window");
  gtk_widget_get_size_request(window->window, &window->default_min_width,
                              &window->default_min_height);
  window->toolbar = adw_toolbar_view_new();
  window->header = adw_header_bar_new();
  adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(window->toolbar),
                               window->header);
  sw_frame_configure(window);
  window->view = GTK_WIDGET(g_object_new(sw_content_get_type(), NULL));
  ((SWContent *)window->view)->owner = window;
  g_signal_connect(window->view, "notify::scale-factor",
                   G_CALLBACK(content_scale_changed), window);
  adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(window->toolbar), window->view);
  adw_window_set_content(ADW_WINDOW(window->window), window->toolbar);
  sw_transparency(window, window->transparent);
  sw_ime_install(window);
  sw_input_init(window);
  g_signal_connect(window->window, "close-request", G_CALLBACK(close_requested),
                   window);
  g_signal_connect(window->window, "realize", G_CALLBACK(realized), window);
  g_signal_connect(window->window, "unrealize", G_CALLBACK(unrealized), window);
  g_signal_connect(window->window, "notify::is-active", G_CALLBACK(changed),
                   window);
  g_signal_connect(window->window, "map", G_CALLBACK(mapped), window);
  g_signal_connect(window->window, "unmap", G_CALLBACK(mapped), window);
  gtk_widget_realize(window->window);
  window->next = app->windows;
  app->windows = window;
  return (SWResult){window, 0};
}
SWSnapshot scoop_window_snapshot(SWWindow *window) {
  sw_snapshot_update(window);
  return window->snapshot;
}
int32_t scoop_window_configured(SWWindow *window) { return window->configured; }
void scoop_window_destroy(SWWindow *window) {
  SWApplication *app = window->application;
  SWWindow **link = &app->windows;
  while (*link && *link != window)
    link = &(*link)->next;
  if (*link)
    *link = window->next;
  sw_accessibility_destroy(window);
  window->destroying = true;
  sw_drag_window_destroy(window);
  sw_drop_window_destroy(window);
  sw_frame_detach(window);
  if (window->size_idle)
    g_source_remove(window->size_idle);
  if (window->hide_idle)
    g_source_remove(window->hide_idle);
  free(window->hit_rects);
  if (window->input_region)
    cairo_region_destroy(window->input_region);
  GdkSurface *surface = sw_surface(window);
  if (surface)
    g_signal_handlers_disconnect_by_data(surface, window);
  g_signal_handlers_disconnect_by_data(window->window, window);
  sw_input_destroy(window);
  g_signal_handlers_disconnect_by_data(window->ime, window);
  g_signal_handlers_disconnect_by_data(window->simple_ime, window);
  gtk_im_context_set_client_widget(window->ime, NULL);
  gtk_im_context_set_client_widget(window->simple_ime, NULL);
  g_clear_object(&window->ime);
  g_clear_object(&window->simple_ime);
  gtk_window_destroy(GTK_WINDOW(window->window));
  g_clear_object(&window->group);
  free((void *)window->document.text);
  free(window->preedit);
  free(window);
}
int64_t scoop_window_title(SWWindow *window, const uint8_t *text,
                           int64_t length) {
  char *title = strndup((const char *)text, length);
  if (!title)
    return ENOMEM;
  gtk_window_set_title(GTK_WINDOW(window->window), title);
  free(title);
  return 0;
}
int64_t sw_request_size(SWWindow *window, double width, double height) {
  if (ceil(width * window->snapshot.scale) > INT_MAX ||
      ceil(height * window->snapshot.scale) > INT_MAX)
    return EOVERFLOW;
  window->requested_width = width;
  window->requested_height = height;
  gtk_widget_queue_resize(window->view);
  int content_width, minimum_width, native_width, native_height;
  gtk_widget_measure(window->toolbar, GTK_ORIENTATION_HORIZONTAL, -1, NULL,
                     &content_width, NULL, NULL);
  gtk_widget_measure(window->window, GTK_ORIENTATION_HORIZONTAL, -1,
                     &minimum_width, &native_width, NULL, NULL);
  // Preserve the requested content width even when the header prefers more.
  // Measuring the window also includes CSS padding used by uncomposited X11.
  double outer_width =
      MAX(minimum_width, ceil(width) + MAX(0, native_width - content_width));
  if (ceil(outer_width * window->snapshot.scale) > INT_MAX)
    return EOVERFLOW;
  gtk_widget_measure(window->window, GTK_ORIENTATION_VERTICAL, (int)outer_width,
                     NULL, &native_height, NULL, NULL);
  if (ceil(native_height * window->snapshot.scale) > INT_MAX)
    return EOVERFLOW;
  window->verify_size = window->application->kind == SW_WAYLAND &&
                        gtk_widget_get_mapped(window->window);
  gtk_window_set_default_size(GTK_WINDOW(window->window), (int)outer_width,
                              native_height);
  return 0;
}
int64_t scoop_window_size(SWWindow *window, double width, double height) {
  window->last_correction_width = window->last_correction_height = 0;
  return sw_request_size(window, width, height);
}
static gboolean hide_window(gpointer data) {
  SWWindow *window = data;
  window->hide_idle = 0;
  gtk_widget_set_visible(window->window, FALSE);
  return G_SOURCE_REMOVE;
}

void sw_set_visible(SWWindow *window, bool visible, bool activate) {
  if (window->hide_idle) {
    g_source_remove(window->hide_idle);
    window->hide_idle = 0;
  }
  if (!visible && window->application->kind == SW_WAYLAND &&
      gtk_widget_get_mapped(window->window)) {
    // Coalesce hide/show within one dispatch. Reassigning the xdg role
    // while the compositor still holds a committed GPU buffer can disconnect
    // the entire display. Keep the GtkNative and renderer alive across remaps.
    window->hide_idle =
        g_idle_add_full(G_PRIORITY_HIGH, hide_window, window, NULL);
  } else if (visible && activate) {
    gtk_window_present(GTK_WINDOW(window->window));
  } else {
    gtk_widget_set_visible(window->window, visible);
  }
  sw_snapshot_update(window);
  sw_wake(window->application);
}

int64_t scoop_window_visible(SWWindow *window, int32_t visible) {
  sw_set_visible(window, visible != 0, false);
  return 0;
}
int64_t scoop_window_focus(SWWindow *window) {
  sw_set_visible(window, true, true);
  return 0;
}
void *scoop_window_gtk_window(SWWindow *window) { return window->window; }
void *scoop_window_gtk_view(SWWindow *window) { return window->view; }
