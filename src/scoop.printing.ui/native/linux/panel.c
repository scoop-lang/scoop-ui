// GTK owns range selection, copy order, n-up layout, spooling, and portal negotiation.
// One PrintOperation per modal lease. All entry points run on GTK's owning thread.
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
// GLib 2.88 g_set_object discards a casted value in an inline function.
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-value"
#endif
#include <gtk/gtk.h>
#include <glib/gstdio.h>
#ifdef __clang__
#pragma clang diagnostic pop
#endif
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

enum {
    COMPLETED = -1, CANCELLED = -2, UNKNOWN = -3, PREVIEW = -4, FAILED = -5,
    DENIED = -6, UNAVAILABLE = -7
};
typedef int32_t (*Notify)(void *, int32_t, void *);

typedef struct Panel Panel;
typedef struct { Panel *panel; } PortalWatch;

struct Panel {
    GtkPrintOperation *op;
    GtkWindow *parent;             // Borrowed from the active window lease.
    GtkWindow *dialog;             // Weak, local backend only.
    GtkPrintContext *drawing;      // Borrowed between draw-page and draw_page_finish.
    Notify notify;
    void *context;
    guint idle;
    guint portal_id;
    PortalWatch *portal;
    GWeakRef delivery;
    gint64 deadline;
    gboolean aborted, confirmed;
    char *spool;
    GStatBuf spool_file;
    int page;
    gboolean finished, stopped, failed, drew, preview, external, unavailable;
};

typedef struct { double width, height, dpi; } Page;
typedef struct {
    int32_t width, height, first, rows;
    double x, y, points_w, points_h;
} Strip;

Page scoop_print_gtk_page(Panel *panel) {
    GtkPrintSettings *settings = gtk_print_operation_get_print_settings(panel->op);
    int resolution = settings ? gtk_print_settings_get_resolution(settings) : 0;
    // GTK's Cairo PDF surface uses 72 points per inch even for high-resolution printers.
    return (Page){gtk_print_context_get_width(panel->drawing),
                  gtk_print_context_get_height(panel->drawing),
                  resolution <= 0 ? 300 : MIN(resolution, 600)};
}

int32_t scoop_print_gtk_strip(Panel *panel, Strip strip, const uint8_t *bgra,
                             int64_t length, int32_t source_y) {
    if (!panel->drawing || panel->stopped || !bgra || strip.width <= 0 || strip.width > 32767 ||
        strip.first < 0 || strip.rows <= 0 || strip.rows > 128 || strip.height < strip.rows ||
        strip.first > strip.height - strip.rows || source_y < 0 || source_y > 2 ||
        length < (int64_t)strip.width * (source_y + strip.rows) * 4 ||
        !isfinite(strip.x) || !isfinite(strip.y) ||
        !isfinite(strip.points_w) || !isfinite(strip.points_h) ||
        strip.points_w <= 0 || strip.points_h <= 0)
        return 0;
    cairo_t *cr = gtk_print_context_get_cairo_context(panel->drawing);
    if (!cr || cairo_status(cr) != CAIRO_STATUS_SUCCESS) return 0;

    // Cairo's paginated surfaces may retain an image beyond the lifetime of the pinned array.
    // The two supported GNU targets are little-endian. Reader pixels are opaque BGRA.
    cairo_surface_t *image = cairo_image_surface_create(CAIRO_FORMAT_RGB24, strip.width, strip.rows);
    if (cairo_surface_status(image) != CAIRO_STATUS_SUCCESS ||
        cairo_image_surface_get_stride(image) != strip.width * 4) {
        cairo_surface_destroy(image);
        return 0;
    }
    size_t stride = (size_t)strip.width * 4;
    memcpy(cairo_image_surface_get_data(image), bgra + stride * source_y, stride * strip.rows);
    cairo_surface_mark_dirty(image);
    cairo_save(cr);
    cairo_translate(cr, strip.x, strip.y);
    cairo_scale(cr, strip.points_w / strip.width, strip.points_h / strip.height);
    cairo_set_antialias(cr, CAIRO_ANTIALIAS_NONE);
    cairo_rectangle(cr, 0, strip.first, strip.width, strip.rows);
    cairo_clip(cr);
    cairo_set_source_surface(cr, image, 0, strip.first);
    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_NEAREST);
    cairo_paint(cr);
    cairo_restore(cr);
    cairo_surface_destroy(image);
    return cairo_status(cr) == CAIRO_STATUS_SUCCESS &&
           cairo_surface_status(cairo_get_target(cr)) == CAIRO_STATUS_SUCCESS;
}

static gboolean next_strip(gpointer data) {
    Panel *panel = data;
    if (!panel->stopped) {
        int result = panel->notify(panel->context, panel->page, panel);
        if (result == 1) return G_SOURCE_CONTINUE;
        if (result == 2) panel->drew = TRUE;
        else {
            panel->failed = TRUE;
            gtk_print_operation_cancel(panel->op);
        }
    }
    panel->idle = 0;
    panel->drawing = NULL;
    gtk_print_operation_draw_page_finish(panel->op);
    return G_SOURCE_REMOVE;
}

static void draw(GtkPrintOperation *op, GtkPrintContext *context, gint page, gpointer data) {
    Panel *panel = data;
    if (panel->stopped || panel->failed || page < 0) {
        if (page < 0) panel->failed = TRUE;
        gtk_print_operation_cancel(op);
        return;
    }
    // Do not run a nested main loop or keep the window unresponsive for an entire raster.
    gtk_print_operation_set_defer_drawing(op);
    panel->drawing = context;
    panel->page = page;
    panel->idle = g_idle_add(next_strip, panel);
}

static gboolean preview(GtkPrintOperation *op, GtkPrintOperationPreview *previewer,
                        GtkPrintContext *context, GtkWindow *parent, gpointer data) {
    (void)previewer; (void)parent;
    Panel *panel = data;
    panel->preview = TRUE;
    if (!panel->external || panel->stopped) {
        // A handled preview must supply a Cairo context, even when immediately cancelled.
        // Do not run GTK's default handler, which creates a temporary PDF before drawing.
        cairo_surface_t *empty = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 1, 1);
        cairo_t *cr = cairo_create(empty);
        gtk_print_context_set_cairo_context(context, cr, 72, 72);
        cairo_destroy(cr);
        cairo_surface_destroy(empty);
        panel->stopped = TRUE;
        gtk_print_operation_cancel(op);
        return TRUE;
    }
    return FALSE; // Keep GTK's preview implementation. It never enters the printer path.
}

// The portal backend creates a private gtkprintXXXXXX placeholder, then the
// file backend atomically replaces it. Remember only this generated path and
// its observed inode. Never remove a local print-to-file destination.
static gboolean spool_info(const char *path, GStatBuf *info) {
    return !g_lstat(path, info) && S_ISREG(info->st_mode) &&
           info->st_uid == geteuid() && info->st_nlink == 1;
}

static char *portal_placeholder(GtkPrintOperation *op, GStatBuf *file) {
    GtkPrintSettings *settings = gtk_print_operation_get_print_settings(op);
    const char *uri = settings ? gtk_print_settings_get(settings, GTK_PRINT_SETTINGS_OUTPUT_URI) : NULL;
    char *path = uri ? g_filename_from_uri(uri, NULL, NULL) : NULL;
    if (!path) return NULL;
    char *dir = g_path_get_dirname(path);
    char *name = g_path_get_basename(path);
    if (strcmp(dir, g_get_tmp_dir()) || !g_str_has_prefix(name, "gtkprint") ||
        strlen(name) != 14 || !spool_info(path, file) || file->st_size)
        g_clear_pointer(&path, g_free);
    g_free(dir);
    g_free(name);
    return path;
}

static void record_portal_output(Panel *panel) {
    // There is exactly one replacement, from an empty file opened by GTK to
    // the generated spool data. Do not keep updating the identity afterwards.
    if (!panel->spool || panel->spool_file.st_size) return;
    GStatBuf file;
    if (spool_info(panel->spool, &file) && file.st_size > 0 &&
        file.st_dev == panel->spool_file.st_dev)
        panel->spool_file = file;
}

static void status_changed(GtkPrintOperation *op, gpointer data) {
    Panel *panel = data;
    GtkPrintStatus status = gtk_print_operation_get_status(op);
    if (status == GTK_PRINT_STATUS_FINISHED_ABORTED) panel->aborted = TRUE;
    if (status == GTK_PRINT_STATUS_FINISHED) panel->confirmed = TRUE;
    if (!panel->portal) return;
    if (status == GTK_PRINT_STATUS_PREPARING && !panel->spool)
        panel->spool = portal_placeholder(op, &panel->spool_file);
    else if (status == GTK_PRINT_STATUS_SENDING_DATA) record_portal_output(panel);
}

// ::done(APPLY) can precede even the first write to a file. GTK retains the
// operation until the asynchronous GtkPrintJob or portal D-Bus send returns.
// Keep the owner's loop alive without keeping the operation alive ourselves.
static gboolean delivered(gpointer data) {
    Panel *panel = data;
    GObject *active = g_weak_ref_get(&panel->delivery);
    if (active) {
        if (g_get_monotonic_time() < panel->deadline) {
            g_object_unref(active);
            return G_SOURCE_CONTINUE;
        }
        // No acknowledgement. Do not unlink an in-flight file or attempt a retry.
        panel->aborted = TRUE;
        g_clear_pointer(&panel->spool, g_free);
        g_signal_handlers_disconnect_by_data(active, panel);
        g_object_unref(active);
    }
    g_weak_ref_clear(&panel->delivery);
    panel->idle = 0;
    // GTK 4.18 does not signal SENDING_DATA or FINISHED on its portal path,
    // including when the Print D-Bus call fails after ::done(APPLY).
    if (panel->portal) record_portal_output(panel);
    int code = panel->aborted || (panel->portal && !panel->confirmed) ? UNKNOWN : COMPLETED;
    panel->notify(panel->context, code, panel);
    return G_SOURCE_REMOVE;
}

static void done(GtkPrintOperation *op, GtkPrintOperationResult result, gpointer data) {
    Panel *panel = data;
    if (panel->finished || result == GTK_PRINT_OPERATION_RESULT_IN_PROGRESS) return;
    panel->finished = TRUE;
    int code = FAILED;
    if (panel->unavailable) code = UNAVAILABLE;
    else if (panel->preview && !panel->external) code = DENIED;
    else if (panel->failed) code = FAILED;
    else if (result == GTK_PRINT_OPERATION_RESULT_CANCEL) code = CANCELLED;
    else if (result == GTK_PRINT_OPERATION_RESULT_APPLY && panel->drew)
        code = panel->preview ? PREVIEW : COMPLETED;
    else if (panel->drew) code = UNKNOWN;
    if (code == COMPLETED) {
        panel->deadline = g_get_monotonic_time() + 60 * G_TIME_SPAN_SECOND;
        g_weak_ref_init(&panel->delivery, op);
        panel->op = NULL;
        g_object_unref(op);
        panel->idle = g_timeout_add(20, delivered, panel);
    } else panel->notify(panel->context, code, panel);
}

// GTK 4.18+ may return IN_PROGRESS and omit ::done if PreparePrint cannot even
// reach the portal service. A bus watch does not issue a second print request.
static void portal_gone(GDBusConnection *connection, const char *name, gpointer data) {
    (void)connection; (void)name;
    Panel *panel = ((PortalWatch *)data)->panel;
    if (!panel || panel->finished ||
        gtk_print_operation_get_status(panel->op) != GTK_PRINT_STATUS_INITIAL)
        return;
    panel->unavailable = TRUE;
    panel->stopped = TRUE;
    gtk_print_operation_cancel(panel->op);
    done(panel->op, GTK_PRINT_OPERATION_RESULT_ERROR, panel);
}

// gtk_print_operation_cancel stops rendering but does not close a pending Unix dialog.
// Only remember a newly-created native dialog transient for the leased window.
static GtkWindow *local_dialog(GtkWindow *owner) {
    GType type = g_type_from_name("GtkPrintUnixDialog");
    if (!type) return NULL;
    GListModel *windows = gtk_window_get_toplevels();
    for (guint i = 0; i < g_list_model_get_n_items(windows); ++i) {
        GtkWindow *window = g_list_model_get_item(windows, i);
        if (G_TYPE_CHECK_INSTANCE_TYPE(window, type) && gtk_window_get_transient_for(window) == owner)
            return window;
        g_object_unref(window);
    }
    return NULL;
}

Panel *scoop_print_gtk_begin(GtkWindow *parent, int32_t pages, const char *title,
                            int32_t external, Notify notify, void *context) {
    if (!GTK_IS_WINDOW(parent) || pages <= 0 || !title || !notify) return NULL;
    GtkWindow *existing = local_dialog(parent);
    if (existing) {
        g_object_unref(existing);
        return NULL;
    }
    Panel *panel = g_new0(Panel, 1);
    panel->parent = parent;
    panel->notify = notify;
    panel->context = context;
    panel->external = external;
    GtkPrintOperation *op = panel->op = gtk_print_operation_new();
    gtk_print_operation_set_allow_async(op, TRUE);
    gtk_print_operation_set_unit(op, GTK_UNIT_POINTS);
    gtk_print_operation_set_embed_page_setup(op, TRUE);
    gtk_print_operation_set_job_name(op, title);
    gtk_print_operation_set_n_pages(op, pages);
    g_signal_connect(op, "draw-page", G_CALLBACK(draw), panel);
    g_signal_connect(op, "status-changed", G_CALLBACK(status_changed), panel);
    g_signal_connect(op, "preview", G_CALLBACK(preview), panel);
    g_signal_connect(op, "done", G_CALLBACK(done), panel);
    GError *error = NULL;
    GtkPrintOperationResult result = gtk_print_operation_run(
        op, GTK_PRINT_OPERATION_ACTION_PRINT_DIALOG, parent, &error);
    if (error) {
        g_error_free(error);
        result = GTK_PRINT_OPERATION_RESULT_ERROR;
    }
    if (result != GTK_PRINT_OPERATION_RESULT_IN_PROGRESS) done(op, result, panel);
    else if (!panel->finished && (panel->dialog = local_dialog(parent))) {
        g_object_add_weak_pointer(G_OBJECT(panel->dialog), (gpointer *)&panel->dialog);
        g_object_unref(panel->dialog);
    } else if (!panel->finished && gtk_print_operation_get_status(op) == GTK_PRINT_STATUS_INITIAL) {
        panel->portal = g_new(PortalWatch, 1);
        panel->portal->panel = panel;
        panel->portal_id = g_bus_watch_name(G_BUS_TYPE_SESSION, "org.freedesktop.portal.Desktop",
            G_BUS_NAME_WATCHER_FLAGS_AUTO_START, NULL, portal_gone, panel->portal, g_free);
    }
    return panel;
}

// GTK does not expose the pending portal's Request.Close handle. It may still
// receive an approval long after the app has retired the panel. This callback
// is native-only and has no dependency on the session, document or window lease.
static void reject_late_approval(GtkPrintOperation *op, GtkPrintContext *context, gpointer data) {
    (void)context; (void)data;
    gtk_print_operation_cancel(op);
    GStatBuf file;
    char *empty = portal_placeholder(op, &file);
    if (empty) {
        g_unlink(empty);
        g_free(empty);
    }
}

void scoop_print_gtk_cancel(Panel *panel) {
    if (panel->finished || panel->stopped) return;
    panel->stopped = TRUE;
    gtk_print_operation_cancel(panel->op);
    if (panel->dialog) gtk_window_close(panel->dialog);
    else if (panel->portal && gtk_print_operation_get_status(panel->op) == GTK_PRINT_STATUS_INITIAL) {
        // GTK holds a raw pointer for unexporting the parent after PreparePrint.
        // Retain the native object, not a lease that prevents host shutdown.
        g_object_set_data_full(G_OBJECT(panel->op), "scoop-pending-print-owner",
                               g_object_ref(panel->parent), g_object_unref);
        g_signal_connect(panel->op, "begin-print", G_CALLBACK(reject_late_approval), NULL);
        done(panel->op, GTK_PRINT_OPERATION_RESULT_CANCEL, panel);
    }
}

void scoop_print_gtk_release(Panel *panel) {
    if (panel->idle) g_source_remove(panel->idle);
    if (panel->portal) {
        // GLib may have queued a final notification before unwatching the name.
        panel->portal->panel = NULL;
        g_bus_unwatch_name(panel->portal_id);
    }
    if (panel->dialog)
        g_object_remove_weak_pointer(G_OBJECT(panel->dialog), (gpointer *)&panel->dialog);
    if (panel->op) {
        g_signal_handlers_disconnect_by_data(panel->op, panel);
        g_object_unref(panel->op);
    }
    if (panel->spool) {
        GStatBuf file;
        if (spool_info(panel->spool, &file) && file.st_dev == panel->spool_file.st_dev &&
            file.st_ino == panel->spool_file.st_ino)
            g_unlink(panel->spool);
        g_free(panel->spool);
    }
    g_free(panel);
}
