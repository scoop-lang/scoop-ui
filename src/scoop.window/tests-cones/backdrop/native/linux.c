#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-value"
#include <gtk/gtk.h>
#pragma clang diagnostic pop
#include <stdint.h>

int64_t scoop_test_backdrop_query(void *window_pointer, void *view_pointer,
                                  int32_t field) {
  switch (field) {
  case 0:
    return (int64_t)(uintptr_t)view_pointer;
  case 1:
    return gtk_widget_has_css_class(GTK_WIDGET(window_pointer),
                                    "scoop-transparent");
  default:
    return -1;
  }
}
