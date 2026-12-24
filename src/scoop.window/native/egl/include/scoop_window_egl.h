#ifndef SCOOP_WINDOW_EGL_H
#define SCOOP_WINDOW_EGL_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* The connection is borrowed under a NativeWindowLease. The returned native
 * window has one reference, released with
 * the platform native window release function. */
typedef struct {
  void *window;
  uint64_t generation;
  int32_t width, height;
  double scale;
  int32_t drawable;
} ScoopEglSurface;
ScoopEglSurface scoop_window_egl_acquire_surface(void *connection);
int32_t scoop_window_egl_surface_current(void *connection, uint64_t generation);
void *scoop_window_egl_event_loop(void *connection);
int32_t scoop_window_egl_claim_renderer(void *connection, void *renderer,
                                        int (*retire)(void *));
void scoop_window_egl_release_renderer(void *connection, void *renderer);

#ifdef __cplusplus
}
#endif
#endif
