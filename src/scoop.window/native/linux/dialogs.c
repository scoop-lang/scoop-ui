#include "../dialogs.h"
#include "window.h"

typedef struct {
  SWApplication *application;
  SWWindow *owner;
  GtkFileDialog *dialog;
  GCancellable *cancel;
  GtkFileFilter *filter;
  GPtrArray *extensions;
  GtkWidget *chooser;
  GPtrArray *paths;
  char *domain;
  int kind, outcome;
  int64_t error;
  bool started, cancelled;
} SWFileDialog;

SWResult scoop_window_file_create(SWApplication *application, SWWindow *owner,
                                  int32_t kind) {
  SWFileDialog *session = calloc(1, sizeof(*session));
  if (!session)
    return (SWResult){NULL, ENOMEM};
  session->application = application;
  session->owner = owner;
  session->kind = kind;
  session->dialog = gtk_file_dialog_new();
  gtk_file_dialog_set_modal(session->dialog, TRUE);
  session->cancel = g_cancellable_new();
  session->paths = g_ptr_array_new_with_free_func(g_free);
  return (SWResult){session, 0};
}

int64_t scoop_window_file_option(SWFileDialog *session, int32_t field,
                                 const uint8_t *data, int64_t length) {
  char *text = g_strndup((const char *)data, (gsize)length);
  int64_t result = 0;
  if (!field)
    gtk_file_dialog_set_title(session->dialog, text);
  else if (field == 1) {
    GFile *directory = g_file_new_for_path(text);
    gtk_file_dialog_set_initial_folder(session->dialog, directory);
    g_object_unref(directory);
  } else if (field == 2) {
    char *name = g_filename_to_utf8(text, -1, NULL, NULL, NULL);
    if (name) {
      gtk_file_dialog_set_initial_name(session->dialog, name);
      g_free(name);
    } else
      result = -1;
  } else if (field == 3) {
    if (session->kind == 2) {
      if (!session->extensions)
        session->extensions = g_ptr_array_new_with_free_func(g_free);
      g_ptr_array_add(session->extensions, g_strdup(text));
    }
    if (!session->filter) {
      session->filter = gtk_file_filter_new();
      GListStore *filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
      g_list_store_append(filters, session->filter);
      gtk_file_dialog_set_filters(session->dialog, G_LIST_MODEL(filters));
      gtk_file_dialog_set_default_filter(session->dialog, session->filter);
      g_object_unref(filters);
    }
    const char *previous = gtk_file_filter_get_name(session->filter);
    char *name = previous ? g_strdup_printf("%s, *.%s", previous, text)
                          : g_strdup_printf("*.%s", text);
    gtk_file_filter_set_name(session->filter, name);
    gtk_file_filter_add_suffix(session->filter, text);
    g_free(name);
  } else
    result = -4;
  g_free(text);
  return result;
}

static void add_path(SWFileDialog *session, GFile *file) {
  char *path = g_file_get_path(file);
  if (path)
    g_ptr_array_add(session->paths, path);
  else {
    session->outcome = 3;
    session->error = -1;
  }
}

static void finished(GObject *source, GAsyncResult *result, gpointer context) {
  SWFileDialog *session = context;
  GError *error = NULL;
  if (session->kind == 1) {
    GListModel *files =
        gtk_file_dialog_open_multiple_finish(session->dialog, result, &error);
    if (files) {
      for (guint index = 0; index < g_list_model_get_n_items(files); ++index) {
        GFile *file = g_list_model_get_item(files, index);
        add_path(session, file);
        g_object_unref(file);
      }
      g_object_unref(files);
    }
  } else {
    GFile *file =
        session->kind == 0
            ? gtk_file_dialog_open_finish(session->dialog, result, &error)
        : session->kind == 2
            ? gtk_file_dialog_save_finish(session->dialog, result, &error)
            : gtk_file_dialog_select_folder_finish(session->dialog, result,
                                                   &error);
    if (file) {
      add_path(session, file);
      g_object_unref(file);
    }
  }
  if (error) {
    if (g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_DISMISSED) ||
        g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_CANCELLED) ||
        g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
      session->outcome = 2;
    else {
      session->outcome = 3;
      session->error = error->code;
      session->domain = g_strdup(g_quark_to_string(error->domain));
    }
    g_error_free(error);
  } else if (!session->outcome) {
    if (session->paths->len)
      session->outcome = 1;
    else {
      session->outcome = 3;
      session->error = EIO;
      session->domain = g_strdup("GtkFileDialog");
    }
  }
  sw_wake(session->application);
}

// GtkFileDialog does not expose changes to the selected filter. Use the
// interactive GTK4 chooser only for multi-format saves, so the filename is
// updated before GTK asks for overwrite confirmation.
G_GNUC_BEGIN_IGNORE_DEPRECATIONS
static void format_changed(GtkFileChooser *chooser, GParamSpec *spec,
                           gpointer context) {
  SWFileDialog *session = context;
  GtkFileFilter *filter = gtk_file_chooser_get_filter(chooser);
  if (!filter)
    return;
  const char *ext = g_object_get_data(G_OBJECT(filter), "sw-extension");
  if (!ext)
    return;
  char *name = gtk_file_chooser_get_current_name(chooser);
  if (name && *name) {
    char *dot = strrchr(name, '.');
    if (dot && dot != name) {
      for (guint i = 0; i < session->extensions->len; ++i) {
        if (!g_ascii_strcasecmp(dot + 1, session->extensions->pdata[i])) {
          *dot = 0;
          break;
        }
      }
    }
    char *updated = g_strconcat(name, ".", ext, NULL);
    gtk_file_chooser_set_current_name(chooser, updated);
    g_free(updated);
  }
  g_free(name);
}

static void save_response(GtkDialog *dialog, int response, gpointer context) {
  SWFileDialog *session = context;
  session->chooser = NULL;
  if (!session->cancelled && response == GTK_RESPONSE_ACCEPT) {
    GFile *file = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dialog));
    if (file) {
      add_path(session, file);
      g_object_unref(file);
    }
    if (!session->outcome) {
      session->outcome = session->paths->len ? 1 : 3;
      if (!session->paths->len)
        session->error = EIO;
    }
  } else
    session->outcome = 2;
  g_signal_handlers_disconnect_by_data(dialog, session);
  gtk_window_destroy(GTK_WINDOW(dialog));
  sw_wake(session->application);
}

static void save_with_formats(SWFileDialog *session, GtkWindow *parent) {
  const char *title = gtk_file_dialog_get_title(session->dialog);
  GtkWidget *widget = gtk_file_chooser_dialog_new(
      title ? title : g_dgettext("gtk40", "Save As"), parent,
      GTK_FILE_CHOOSER_ACTION_SAVE, g_dgettext("gtk40", "_Cancel"),
      GTK_RESPONSE_CANCEL, g_dgettext("gtk40", "_Save"), GTK_RESPONSE_ACCEPT,
      NULL);
  session->chooser = widget;
  GtkFileChooser *chooser = GTK_FILE_CHOOSER(widget);
  gtk_window_set_modal(GTK_WINDOW(widget), TRUE);
  gtk_dialog_set_default_response(GTK_DIALOG(widget), GTK_RESPONSE_ACCEPT);
  for (guint i = 0; i < session->extensions->len; ++i) {
    const char *ext = session->extensions->pdata[i];
    GtkFileFilter *filter = gtk_file_filter_new();
    if (g_object_is_floating(filter))
      filter = g_object_ref_sink(filter);
    char *pattern = g_strconcat("*.", ext, NULL);
    gtk_file_filter_set_name(filter, pattern);
    g_free(pattern);
    gtk_file_filter_add_suffix(filter, ext);
    g_object_set_data_full(G_OBJECT(filter), "sw-extension", g_strdup(ext),
                           g_free);
    gtk_file_chooser_add_filter(chooser, filter);
    if (!i)
      gtk_file_chooser_set_filter(chooser, filter);
    g_object_unref(filter);
  }
  GFile *folder = gtk_file_dialog_get_initial_folder(session->dialog);
  const char *name = gtk_file_dialog_get_initial_name(session->dialog);
  if (folder)
    gtk_file_chooser_set_current_folder(chooser, folder, NULL);
  if (name)
    gtk_file_chooser_set_current_name(chooser, name);
  g_signal_connect(widget, "notify::filter", G_CALLBACK(format_changed), session);
  g_signal_connect(widget, "response", G_CALLBACK(save_response), session);
  gtk_window_present(GTK_WINDOW(widget));
}
G_GNUC_END_IGNORE_DEPRECATIONS

void scoop_window_file_start(SWFileDialog *session) {
  if (session->outcome)
    return;
  session->started = true;
  GtkWindow *parent =
      session->owner ? GTK_WINDOW(session->owner->window) : NULL;
  switch (session->kind) {
  case 0:
    gtk_file_dialog_open(session->dialog, parent, session->cancel, finished,
                         session);
    break;
  case 1:
    gtk_file_dialog_open_multiple(session->dialog, parent, session->cancel,
                                  finished, session);
    break;
  case 2:
    if (session->extensions && session->extensions->len > 1)
      save_with_formats(session, parent);
    else
      gtk_file_dialog_save(session->dialog, parent, session->cancel, finished,
                           session);
    break;
  case 3:
    gtk_file_dialog_select_folder(session->dialog, parent, session->cancel,
                                  finished, session);
    break;
  default:
    session->error = EINVAL;
    session->outcome = 3;
    sw_wake(session->application);
  }
}
int32_t scoop_window_file_cancel(SWFileDialog *session) {
  if (session->outcome || session->cancelled)
    return 0;
  session->cancelled = true;
  if (session->chooser)
    gtk_window_close(GTK_WINDOW(session->chooser));
  else if (session->started)
    g_cancellable_cancel(session->cancel);
  else
    session->outcome = 2;
  sw_wake(session->application);
  return 1;
}
SWFileResult scoop_window_file_result(SWFileDialog *session) {
  return (SWFileResult){session->outcome, session->error, session->paths->len,
                        (const uint8_t *)session->domain,
                        session->domain ? (int64_t)strlen(session->domain) : 0};
}
SWFilePath scoop_window_file_path(SWFileDialog *session, int64_t index) {
  const char *path = g_ptr_array_index(session->paths, (guint)index);
  return (SWFilePath){(const uint8_t *)path, (int64_t)strlen(path)};
}
void scoop_window_file_release(SWFileDialog *session) {
  g_object_unref(session->dialog);
  g_object_unref(session->cancel);
  g_clear_object(&session->filter);
  g_clear_pointer(&session->extensions, g_ptr_array_unref);
  g_ptr_array_unref(session->paths);
  g_free(session->domain);
  free(session);
}
