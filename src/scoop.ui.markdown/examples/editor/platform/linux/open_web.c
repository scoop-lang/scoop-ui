#include <gio/gio.h>
#include <stdbool.h>
#include <stdint.h>

bool scoop_markdown_open_web(const uint8_t *bytes, int64_t length) {
  char *uri = g_strndup((const char *)bytes, (gsize)length);
  bool opened = g_app_info_launch_default_for_uri(uri, NULL, NULL);
  g_free(uri);
  return opened;
}
