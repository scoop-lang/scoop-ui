#ifndef SCOOP_WINDOW_HMOS_H
#define SCOOP_WINDOW_HMOS_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* The connection is borrowed under a NativeWindowLease. The returned native
 * window has one reference, released with
 * OH_NativeWindow_NativeObjectUnreference. */
typedef struct {
  void *window;
  uint64_t generation;
  int32_t width, height;
  double scale;
  int32_t drawable;
} ScoopHmosSurface;
ScoopHmosSurface scoop_window_hmos_acquire_surface(void *connection);
int32_t scoop_window_hmos_surface_current(void *connection,
                                          uint64_t generation);
void *scoop_window_hmos_event_loop(void *connection);
int32_t scoop_window_hmos_claim_renderer(void *connection, void *renderer);
void scoop_window_hmos_release_renderer(void *connection, void *renderer);

#ifdef __cplusplus
}
#endif
#endif
