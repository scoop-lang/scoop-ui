#ifndef SCOOP_WINDOW_HMOS_DESKTOP_INPUT_H
#define SCOOP_WINDOW_HMOS_DESKTOP_INPUT_H

#include "../clicks.h"
#include "../input.h"

/* Ctrl chords can report uppercase letters or control characters even with
 * Shift up. Derive the shortcut from KeyCode and keep the modifiers separate.
 * Ctrl+Alt and ordinary typing retain the active keyboard layout. */
static inline uint32_t swh_key_scalar(uint32_t code, uint32_t scalar,
                                      int64_t modifiers) {
  bool ctrl = (modifiers & (1 | 4)) == 1;
  if (ctrl && code >= 2017 && code <= 2042)
    return 'a' + code - 2017;
  if (ctrl && code >= 2000 && code <= 2009)
    return '0' + code - 2000;
  if (scalar >= 0x20 && scalar != 0x7f)
    return scalar;
  if (code >= 2000 && code <= 2009 && !(modifiers & 23))
    return '0' + code - 2000;
  if (code >= 2103 && code <= 2112 && (modifiers & 64) && !(modifiers & 23))
    return '0' + code - 2103;
  return scalar;
}

static inline bool swh_should_commit(uint32_t code, uint32_t scalar,
                                     int64_t modifiers, bool active,
                                     bool composing) {
  if (!active || composing || (modifiers & (1 | 4 | 8 | 16)) || scalar < 0x20 ||
      (scalar >= 0x7f && scalar <= 0x9f))
    return false;
  /* Named editing/navigation keys already have a command path. */
  return !(code >= 2012 && code <= 2015) && code != 2049 && code != 2054 &&
         code != 2055 && !(code >= 2067 && code <= 2102) && code != 2119;
}

typedef struct {
  SWClicks clicks;
  int64_t touch; /* zero for hardware, positive contact ID for emulated mouse */
  int32_t left, right, middle, back, forward, contact;
} SWHPointerState;

/* Keep the original count for each down/up pair, even across chords. */
static inline int32_t *swh_button_count(SWHPointerState *state, int button) {
  switch (button) {
  case 0:
    return &state->left;
  case 1:
    return &state->right;
  case 2:
    return &state->middle;
  case 3:
    return &state->back;
  case 4:
    return &state->forward;
  default:
    return 0;
  }
}

static inline bool swh_pressed(const SWHPointerState *state) {
  return state->left || state->right || state->middle || state->back ||
         state->forward || state->contact;
}

static inline bool swh_cancel_pointer(SWHPointerState *state) {
  bool active = swh_pressed(state);
  sw_clicks_reset(&state->clicks);
  state->touch = 0;
  state->left = state->right = state->middle = 0;
  state->back = state->forward = state->contact = 0;
  return active;
}

/* One stream owns a drag until release or cancellation. Mouse events are
 * independent of synthetic touch contacts forwarded by some XComponents. */
static inline bool swh_route_pointer(SWHPointerState *state, int64_t touch,
                                     uint32_t ms, SWPointerData *event) {
  int button = touch ? 5 : event->button;
  int32_t *count;
  if (touch != state->touch) {
    if (!touch || event->kind != SWPointerPressed || swh_pressed(state))
      return false;
    state->touch = touch;
  }
  if (event->kind == SWPointerCancelled)
    return swh_cancel_pointer(state);
  if (event->kind == SWPointerMoved)
    sw_clicks_move(&state->clicks, event->x, event->y, 5, 5);
  if (event->kind != SWPointerPressed && event->kind != SWPointerReleased)
    return true;
  count = touch ? &state->contact : swh_button_count(state, button);
  if (!count)
    return false;
  if (event->kind == SWPointerPressed) {
    if (*count)
      return false;
    *count = sw_clicks_press(&state->clicks, ms, button, event->x, event->y,
                             450, 10, 10, false);
    event->click_count = *count;
  } else {
    if (!*count)
      return false;
    event->click_count = *count;
    *count = 0;
    state->touch = 0;
  }
  return true;
}

#endif
