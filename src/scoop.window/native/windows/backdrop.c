#include "window.h"

enum {
  SW_DWM_SYSTEM_BACKDROP_TYPE = 38,
  SW_DWM_BACKDROP_NONE = 1,
  SW_DWM_BACKDROP_BLUR = 3
};

static int64_t backdrop_status(HRESULT status) {
  if (SUCCEEDED(status))
    return 0;
  if (status == E_INVALIDARG || status == E_NOTIMPL ||
      status == HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED) ||
      status == DWM_E_COMPOSITIONDISABLED)
    return -1;
  return (int64_t)(uint32_t)status;
}

SWBackdropCapabilities scoop_window_backdrop_capabilities(SWWindow *window) {
  DWORD value = 0;
  HRESULT status = DwmGetWindowAttribute(
      window->hwnd, SW_DWM_SYSTEM_BACKDROP_TYPE, &value, sizeof(value));
  return (SWBackdropCapabilities){backdrop_status(status),
                                  SUCCEEDED(status) ? SW_BACKDROP_BLUR : 0};
}

int64_t sw_background_invalidate(SWWindow *window) {
  if (InvalidateRect(window->hwnd, NULL, TRUE))
    return 0;
  DWORD error = GetLastError();
  return error ? error : ERROR_GEN_FAILURE;
}

LRESULT sw_background_erase(SWWindow *window, HDC context) {
  RECT bounds;
  // Black clears the GDI redirection bitmap inside the DWM glass region.
  HBRUSH brush = window->transparent || window->blur
                     ? (HBRUSH)GetStockObject(BLACK_BRUSH)
                     : GetSysColorBrush(COLOR_WINDOW);
  if (!GetClientRect(window->hwnd, &bounds) ||
      !FillRect(context, &bounds, brush)) {
    DWORD error = GetLastError();
    sw_fail(window->application, error ? error : ERROR_GEN_FAILURE);
    return 0;
  }
  return 1;
}

int64_t scoop_window_blur(SWWindow *window, int32_t value) {
  bool enabled = value != 0;
  if (!enabled && !window->blur)
    return 0;

  DWORD previous_type = SW_DWM_BACKDROP_NONE;
  HRESULT status =
      DwmGetWindowAttribute(window->hwnd, SW_DWM_SYSTEM_BACKDROP_TYPE,
                            &previous_type, sizeof(previous_type));
  int64_t error = backdrop_status(status);
  bool unavailable = error == -1;
  if (error && (enabled || !unavailable))
    return error;

  if (!unavailable) {
    DWORD type = enabled ? SW_DWM_BACKDROP_BLUR : SW_DWM_BACKDROP_NONE;
    status = DwmSetWindowAttribute(window->hwnd, SW_DWM_SYSTEM_BACKDROP_TYPE,
                                   &type, sizeof(type));
    error = backdrop_status(status);
    unavailable = error == -1;
    if (error && (enabled || !unavailable))
      return error;
  }

  bool previous_blur = window->blur;
  window->blur = enabled;
  error = sw_frame_margins(window);
  if (!error)
    error = sw_background_invalidate(window);
  if (!error)
    return 0;

  window->blur = previous_blur;
  HRESULT restored = S_OK;
  if (!unavailable)
    restored = DwmSetWindowAttribute(window->hwnd, SW_DWM_SYSTEM_BACKDROP_TYPE,
                                     &previous_type, sizeof(previous_type));
  int64_t restored_margins = sw_frame_margins(window);
  if (FAILED(restored))
    return (int64_t)(uint32_t)restored;
  if (restored_margins)
    return restored_margins == -1 ? (int64_t)(uint32_t)DWM_E_COMPOSITIONDISABLED
                                  : restored_margins;
  return error;
}
