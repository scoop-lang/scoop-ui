#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <limits.h>

bool scoop_markdown_open_web(const uint8_t *bytes, int64_t length) {
  if (length <= 0 || length >= INT_MAX) return false;
  int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)bytes, (int)length, NULL, 0);
  if (!size) return false;
  WCHAR *uri = calloc((size_t)size + 1, sizeof(*uri));
  if (!uri) return false;
  bool opened = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)bytes, (int)length, uri, size)
      && (INT_PTR)ShellExecuteW(NULL, L"open", uri, NULL, NULL, SW_SHOWNORMAL) > 32;
  free(uri);
  return opened;
}
