#include "window.h"
#include <X11/extensions/shape.h>
#include <gdk/x11/gdkx.h>

static bool supports_bounding(SWApplication *app) {
  int event, error;
  return app->kind == SW_X11 &&
         XShapeQueryExtension(gdk_x11_display_get_xdisplay(app->display),
                              &event, &error);
}

int32_t scoop_window_frame_capabilities(void) {
  int32_t bits = SW_FRAME_CLIENT | SW_FRAME_EXTENDED | SW_FRAME_SYSTEM_RESIZE |
                 SW_FRAME_MOVE | SW_FRAME_RESIZE | SW_FRAME_MENU |
                 SW_FRAME_SHADOW | SW_FRAME_RESIZE_HIT |
                 SW_FRAME_CLIENT_OUTLINE;
  if (supports_bounding(sw_application))
    bits |= SW_FRAME_REGION;
  if (gdk_display_supports_input_shapes(sw_application->display))
    bits |= SW_FRAME_INPUT | SW_FRAME_IGNORE | SW_FRAME_REQUIRE_INPUT;
  return bits;
}

static bool content_offset(SWWindow *window, double *x, double *y) {
  graphene_point_t origin = GRAPHENE_POINT_INIT(0, 0), point;
  if (!gtk_widget_compute_point(window->view, window->window, &origin, &point))
    return false;
  double native_x, native_y;
  gtk_native_get_surface_transform(GTK_NATIVE(window->window), &native_x,
                                   &native_y);
  *x = point.x + native_x;
  *y = point.y + native_y;
  return true;
}

// GTK owns the default input region (including its external resize band).
// Only replace it while the caller has an override. Layout must never schedule
// another paint just to reapply an unchanged region.
static void apply_input(SWWindow *window, GdkSurface *surface, bool changed) {
  if (window->ignore_mouse ||
      (window->require_input && !window->input_region)) {
    cairo_region_t *empty = cairo_region_create();
    gdk_surface_set_input_region(surface, empty);
    cairo_region_destroy(empty);
  } else if (window->input_region) {
    gdk_surface_set_input_region(surface, window->input_region);
  } else if (changed) {
    gdk_surface_set_input_region(surface, NULL);
    gtk_widget_queue_allocate(window->window);
  }
  if (changed)
    gdk_surface_queue_render(surface);
}

static void clear_bounding(SWWindow *window) {
  if (!window->bounding_region)
    return;
  GdkSurface *surface = sw_surface(window);
  Display *display = gdk_x11_display_get_xdisplay(window->application->display);
  XShapeCombineMask(display, gdk_x11_surface_get_xid(surface), ShapeBounding, 0,
                    0, None, ShapeSet);
  XFlush(display);
  window->bounding_region = false;
}

void sw_frame_invalidate(SWWindow *window) {
  window->frame_revision += 1;
  free(window->hit_rects);
  window->hit_rects = NULL;
  window->hit_count = 0;
  if (window->input_region) {
    cairo_region_destroy(window->input_region);
    window->input_region = NULL;
    if (window->frame_clock)
      apply_input(window, sw_surface(window), true);
  }
  clear_bounding(window);
  sw_emit(window, 17);
}

uint64_t scoop_window_frame_revision(SWWindow *window) {
  return window->frame_revision;
}

static void sync_geometry(SWWindow *window) {
  double x = 0, y = 0;
  if (window->configured && content_offset(window, &x, &y)) {
    SWSnapshot snapshot = window->snapshot;
    if (snapshot.width != window->frame_width ||
        snapshot.height != window->frame_height ||
        snapshot.scale != window->frame_scale || x != window->frame_x ||
        y != window->frame_y) {
      window->frame_width = snapshot.width;
      window->frame_height = snapshot.height;
      window->frame_scale = snapshot.scale;
      window->frame_x = x;
      window->frame_y = y;
      sw_frame_invalidate(window);
    }
  }
}

static void after_layout(GdkFrameClock *clock, gpointer data) {
  SWWindow *window = data;
  if (window->destroying || !window->configured)
    return;
  sync_geometry(window);
  // A configure carrying the pre-map size may win the first allocation
  // after a request. Give GTK one more layout with its pending default
  // size. Never keep fighting a compositor or an interactive resize.
  if (window->verify_size) {
    window->verify_size = false;
    if (!window->snapshot.maximized && !window->snapshot.fullscreen &&
        !(window->frame_state & GDK_TOPLEVEL_STATE_TILED) &&
        (window->snapshot.width != ceil(window->requested_width) ||
         window->snapshot.height != ceil(window->requested_height)))
      gtk_widget_queue_resize(window->view);
  }
  // GtkWindow may replace our region during a same-size allocation. Reassert
  // it before GDK paints/commits, including when the application is idle.
  apply_input(window, sw_surface(window), false);
}

void sw_frame_attach(SWWindow *window) {
  GdkSurface *surface = sw_surface(window);
  window->frame_clock = g_object_ref(gdk_surface_get_frame_clock(surface));
  g_signal_connect_after(window->frame_clock, "layout",
                         G_CALLBACK(after_layout), window);
  apply_input(window, surface, false);
}

void sw_frame_detach(SWWindow *window) {
  if (window->frame_clock) {
    g_signal_handlers_disconnect_by_data(window->frame_clock, window);
    g_clear_object(&window->frame_clock);
  }
}

void sw_frame_configure(SWWindow *window) {
  int mode = window->frame_mode;
  bool bare = mode == 2;
  gtk_window_set_decorated(GTK_WINDOW(window->window), !bare);
  gtk_widget_set_visible(window->header, mode < 2);
  adw_toolbar_view_set_extend_content_to_top_edge(
      ADW_TOOLBAR_VIEW(window->toolbar), mode == 1);
  // AdwWindow requests 360x200 by default, even with no visible chrome.
  gtk_widget_set_size_request(window->window,
                              bare ? 1 : window->default_min_width,
                              bare ? 1 : window->default_min_height);
  if (bare)
    gtk_widget_add_css_class(window->window, "scoop-client");
  else
    gtk_widget_remove_css_class(window->window, "scoop-client");
  if (mode == 3)
    gtk_widget_add_css_class(window->window, "scoop-client-outline");
  else
    gtk_widget_remove_css_class(window->window, "scoop-client-outline");
}

int64_t scoop_window_frame(SWWindow *window, int32_t mode) {
  if (window->frame_mode == mode)
    return 0;
  double width = window->requested_width, height = window->requested_height;
  if (window->configured && !window->snapshot.maximized &&
      !window->snapshot.fullscreen) {
    width = window->snapshot.width;
    height = window->snapshot.height;
  }
  window->frame_mode = mode;
  sw_frame_configure(window);
  sw_frame_invalidate(window);
  return sw_request_size(window, width, height);
}

SWFrameSnapshot scoop_window_frame_snapshot(SWWindow *window) {
  SWFrameRect layout = sw_frame_unknown();
  if (window->configured) {
    layout =
        (SWFrameRect){0, 0, window->snapshot.width, window->snapshot.height};
    if (window->frame_mode == 1 && !window->snapshot.fullscreen) {
      graphene_point_t origin = GRAPHENE_POINT_INIT(0, 0), point;
      if (gtk_widget_compute_point(window->toolbar, window->view, &origin,
                                   &point)) {
        layout.y = fmax(0, point.y + adw_toolbar_view_get_top_bar_height(
                                         ADW_TOOLBAR_VIEW(window->toolbar)));
        layout.height = fmax(0, layout.height - layout.y);
      } else
        layout = sw_frame_unknown();
    }
  }
  return (SWFrameSnapshot){window->frame_mode, window->configured, layout, NAN};
}

static GtkWidget *find_button(GtkWidget *widget, int role) {
  const char *action =
      GTK_IS_ACTIONABLE(widget)
          ? gtk_actionable_get_action_name(GTK_ACTIONABLE(widget))
          : NULL;
  const char *expected = role == 0   ? "window.close"
                         : role == 1 ? "window.minimize"
                                     : "window.toggle-maximized";
  if (GTK_IS_BUTTON(widget) && action && !strcmp(action, expected))
    return widget;
  for (GtkWidget *child = gtk_widget_get_first_child(widget); child;
       child = gtk_widget_get_next_sibling(child)) {
    GtkWidget *button = find_button(child, role);
    if (button)
      return button;
  }
  return NULL;
}

SWFrameRect scoop_window_frame_button(SWWindow *window, int32_t role) {
  if (!window->configured || window->frame_mode >= 2 ||
      window->snapshot.fullscreen)
    return sw_frame_unknown();
  GtkWidget *button = find_button(window->header, role);
  graphene_rect_t rect;
  if (!button || !gtk_widget_is_visible(button) ||
      !gtk_widget_compute_bounds(button, window->view, &rect) ||
      rect.size.width <= 0 || rect.size.height <= 0)
    return sw_frame_unknown();
  return (SWFrameRect){rect.origin.x, rect.origin.y, rect.size.width,
                       rect.size.height};
}

int64_t scoop_window_shadow(SWWindow *window, int32_t enabled) {
  if (enabled)
    gtk_widget_remove_css_class(window->window, "scoop-no-shadow");
  else
    gtk_widget_add_css_class(window->window, "scoop-no-shadow");
  gtk_widget_queue_resize(window->window);
  return 0;
}

static int64_t set_bounding(SWWindow *window, GdkSurface *surface,
                            cairo_region_t *region) {
  int count = cairo_region_num_rectangles(region);
  // One ShapeSet request replaces the complete region atomically.
  Display *display = gdk_x11_display_get_xdisplay(window->application->display);
  if ((long)count * 2 + 4 > XMaxRequestSize(display))
    return EOVERFLOW;
  XRectangle *rects = g_try_new(XRectangle, count);
  if (count && !rects)
    return ENOMEM;
  for (int i = 0; i < count; ++i) {
    cairo_rectangle_int_t rect;
    cairo_region_get_rectangle(region, i, &rect);
    if (rect.x < SHRT_MIN || rect.x > SHRT_MAX || rect.y < SHRT_MIN ||
        rect.y > SHRT_MAX || rect.width > USHRT_MAX ||
        rect.height > USHRT_MAX) {
      g_free(rects);
      return EOVERFLOW;
    }
    rects[i] = (XRectangle){rect.x, rect.y, rect.width, rect.height};
  }
  gdk_x11_display_error_trap_push(window->application->display);
  XShapeCombineRectangles(display, gdk_x11_surface_get_xid(surface),
                          ShapeBounding, 0, 0, rects, count, ShapeSet,
                          YXBanded);
  g_free(rects);
  if (gdk_x11_display_error_trap_pop(window->application->display))
    return EIO;
  window->bounding_region = true;
  return 0;
}

int64_t scoop_window_region(SWWindow *window, int32_t kind, int32_t present,
                            const SWFrameRect *rects, int64_t count) {
  if (kind == 0 ? !supports_bounding(window->application)
                : kind != 1 || !gdk_display_supports_input_shapes(
                                   window->application->display))
    return present ? -1 : 0;
  GdkSurface *surface = sw_surface(window);
  if (!surface || !window->configured)
    return -2;
  sync_geometry(window);
  if (kind == 0 && !present) {
    clear_bounding(window);
    return 0;
  }
  cairo_region_t *region = NULL;
  if (present) {
    double dx, dy;
    if (!content_offset(window, &dx, &dy))
      return -2;
    double scale = kind == 0 ? gdk_surface_get_scale(surface) : 1;
    region = cairo_region_create();
    for (int64_t i = 0; i < count; ++i) {
      if (rects[i].width == 0 || rects[i].height == 0)
        continue;
      // GDK uses logical coordinates. X Shape expects device pixels.
      double left = floor((rects[i].x + dx) * scale);
      double top = floor((rects[i].y + dy) * scale);
      double right = ceil((rects[i].x + rects[i].width + dx) * scale);
      double bottom = ceil((rects[i].y + rects[i].height + dy) * scale);
      if (!sw_frame_rect_valid(rects[i]) || left < INT_MIN || top < INT_MIN ||
          right > INT_MAX || bottom > INT_MAX || right - left > INT_MAX ||
          bottom - top > INT_MAX) {
        cairo_region_destroy(region);
        return EOVERFLOW;
      }
      cairo_rectangle_int_t rect = {(int)left, (int)top, (int)(right - left),
                                    (int)(bottom - top)};
      cairo_status_t status = cairo_region_union_rectangle(region, &rect);
      if (status != CAIRO_STATUS_SUCCESS) {
        cairo_region_destroy(region);
        return ENOMEM;
      }
    }
    if (cairo_region_status(region) != CAIRO_STATUS_SUCCESS) {
      cairo_region_destroy(region);
      return ENOMEM;
    }
  }
  if (kind == 0) {
    int64_t result = set_bounding(window, surface, region);
    cairo_region_destroy(region);
    return result;
  }
  if (!region && !window->input_region)
    return 0;
  if (region && window->input_region &&
      cairo_region_equal(region, window->input_region)) {
    cairo_region_destroy(region);
    return 0;
  }
  if (window->input_region)
    cairo_region_destroy(window->input_region);
  window->input_region = region;
  if (!window->ignore_mouse)
    apply_input(window, surface, true);
  return 0;
}

int64_t scoop_window_ignore_mouse(SWWindow *window, int32_t enabled) {
  if (!gdk_display_supports_input_shapes(window->application->display))
    return enabled ? -1 : 0;
  if (window->ignore_mouse == (enabled != 0))
    return 0;
  window->ignore_mouse = enabled != 0;
  if (enabled) {
    sw_cancel_pointer(window, SWPointerCaptureLost);
    sw_cancel_contacts(window, SWPointerCaptureLost);
    sw_cancel_gestures(window);
  }
  GdkSurface *surface = sw_surface(window);
  if (surface)
    apply_input(window, surface, true);
  return 0;
}

int64_t scoop_window_hit_regions(SWWindow *window, const SWHitRect *rects,
                                 int64_t count) {
  sync_geometry(window);
  if (count < 0 || (uint64_t)count > SIZE_MAX / sizeof(*rects))
    return EOVERFLOW;
  for (int64_t i = 0; i < count; ++i) {
    if (!sw_frame_rect_valid(rects[i].rect))
      return EINVAL;
    if (rects[i].role < 0 || rects[i].role > 9)
      return -1;
  }
  SWHitRect *copy = count ? malloc((size_t)count * sizeof(*copy)) : NULL;
  if (count && !copy)
    return ENOMEM;
  if (count)
    memcpy(copy, rects, (size_t)count * sizeof(*copy));
  free(window->hit_rects);
  window->hit_rects = copy;
  window->hit_count = (size_t)count;
  return 0;
}

bool sw_frame_pointer(SWWindow *window, GdkEvent *event, double x, double y,
                      int count) {
  if (!event)
    return false;
  bool touch = gdk_event_get_event_type(event) == GDK_TOUCH_BEGIN;
  if (!touch && gdk_event_get_event_type(event) != GDK_BUTTON_PRESS)
    return false;
  int role = sw_frame_hit(window->hit_rects, window->hit_count, x, y);
  if (!touch) {
    guint button = gdk_button_event_get_button(event);
    if (role == 1 &&
        (button == 2 || button == 3 || (button == 1 && count == 2))) {
      sw_titlebar_gesture(window, event,
                          button == 1   ? GDK_TITLEBAR_GESTURE_DOUBLE_CLICK
                          : button == 2 ? GDK_TITLEBAR_GESTURE_MIDDLE_CLICK
                                        : GDK_TITLEBAR_GESTURE_RIGHT_CLICK);
      return true;
    }
    if (button != 1)
      return false;
  }
  if (role == 0 || (role >= 2 && !sw_can_resize(window, role - 2)))
    return false;
  sw_cancel_pointer(window, SWPointerSystemOperation);
  sw_cancel_contacts(window, SWPointerSystemOperation);
  double native_x, native_y;
  gdk_event_get_position(event, &native_x, &native_y);
  if (role == 1)
    gdk_toplevel_begin_move(GDK_TOPLEVEL(sw_surface(window)),
                            gdk_event_get_device(event), 1, native_x, native_y,
                            gdk_event_get_time(event));
  else {
    const GdkSurfaceEdge edges[] = {
        GDK_SURFACE_EDGE_WEST,       GDK_SURFACE_EDGE_EAST,
        GDK_SURFACE_EDGE_NORTH,      GDK_SURFACE_EDGE_SOUTH,
        GDK_SURFACE_EDGE_NORTH_WEST, GDK_SURFACE_EDGE_NORTH_EAST,
        GDK_SURFACE_EDGE_SOUTH_WEST, GDK_SURFACE_EDGE_SOUTH_EAST};
    gdk_toplevel_begin_resize(GDK_TOPLEVEL(sw_surface(window)), edges[role - 2],
                              gdk_event_get_device(event), 1, native_x,
                              native_y, gdk_event_get_time(event));
  }
  return true;
}

void scoop_window_frame_retire(SWWindow *window) {
  free(window->hit_rects);
  window->hit_rects = NULL;
  window->hit_count = 0;
}
