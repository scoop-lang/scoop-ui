#define WIN32_LEAN_AND_MEAN
#include <dwmapi.h>
#include <stdint.h>
#include <windows.h>

static int64_t background_color(HWND window) {
  HDC window_dc = GetDC(window);
  if (!window_dc)
    return -1;
  HDC memory = CreateCompatibleDC(window_dc);
  HBITMAP bitmap = CreateCompatibleBitmap(window_dc, 4, 4);
  ReleaseDC(window, window_dc);
  if (!memory || !bitmap) {
    if (memory)
      DeleteDC(memory);
    if (bitmap)
      DeleteObject(bitmap);
    return -1;
  }
  HGDIOBJ previous = SelectObject(memory, bitmap);
  SendMessageW(window, WM_ERASEBKGND, (WPARAM)memory, 0);
  COLORREF color = GetPixel(memory, 1, 1);
  SelectObject(memory, previous);
  DeleteObject(bitmap);
  DeleteDC(memory);
  return color == CLR_INVALID ? -1 : (int64_t)color;
}

int64_t scoop_test_backdrop_query(void *window_pointer, void *view_pointer,
                                  int32_t field) {
  HWND window = (HWND)window_pointer;
  DWORD value = 0;
  switch (field) {
  case 0:
    return (int64_t)(uintptr_t)window;
  case 1:
    return SUCCEEDED(DwmGetWindowAttribute(window, 38, &value, sizeof(value)))
               ? (int64_t)value
               : -1;
  case 3:
    return background_color(window);
  case 4:
    return GetSysColor(COLOR_WINDOW);
  case 7:
    return SUCCEEDED(DwmGetWindowAttribute(window, 38, &value, sizeof(value)));
  default:
    return -1;
  }
}
