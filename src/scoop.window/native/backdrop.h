#ifndef SCOOP_WINDOW_BACKDROP_H
#define SCOOP_WINDOW_BACKDROP_H

#include <stdint.h>

enum { SW_BACKDROP_BLUR = 1 };

typedef struct {
  int64_t error;
  int32_t flags;
} SWBackdropCapabilities;

#endif
