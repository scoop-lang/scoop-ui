#import <AppKit/AppKit.h>
#include <stdint.h>
#include <stdatomic.h>

static atomic_int widths_ready;
static double widths[2];

static double switcher_width(id node, int64_t *remaining) {
  NSString *name = [node accessibilityLabel];
  if (name.length == 0)
    name = [node accessibilityTitle];
  if ([[node accessibilityRole] isEqualToString:NSAccessibilityButtonRole] &&
      ([name hasPrefix:@"Collapse "] || [name hasPrefix:@"Expand "])) {
    if (*remaining == 0)
      return NSWidth([node accessibilityFrame]);
    --*remaining;
  }
  for (id child in [node accessibilityChildren]) {
    double width = switcher_width(child, remaining);
    if (width >= 0)
      return width;
  }
  return -1;
}

void scoop_tree_test_request_switcher_widths(void *handle) {
  NSView *view = (__bridge NSView *)handle;
  atomic_store_explicit(&widths_ready, 0, memory_order_release);
  // Collection getters enter managed queries after the original foreign call.
  dispatch_async(dispatch_get_main_queue(), ^{
    int64_t ordinal = 0;
    widths[0] = switcher_width(view, &ordinal);
    ordinal = 1;
    widths[1] = switcher_width(view, &ordinal);
    atomic_store_explicit(&widths_ready, 1, memory_order_release);
  });
}

double scoop_tree_test_switcher_width(int64_t ordinal) {
  if (ordinal < 0 || ordinal > 1)
    return -1;
  if (!atomic_load_explicit(&widths_ready, memory_order_acquire))
    return -2;
  return widths[ordinal];
}
