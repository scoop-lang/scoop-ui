#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#include <stdint.h>

int64_t scoop_test_backdrop_query(void *window_pointer, void *view_pointer,
                                  int32_t field) {
  NSWindow *window = (__bridge NSWindow *)window_pointer;
  NSView *view = (__bridge NSView *)view_pointer;
  NSVisualEffectView *effect = nil;
  for (NSView *child in window.contentView.subviews)
    if ([child isKindOfClass:NSVisualEffectView.class])
      effect = (NSVisualEffectView *)child;
  switch (field) {
  case 0:
    return (int64_t)(uintptr_t)view_pointer;
  case 1:
    return effect != nil;
  case 2:
    return window.opaque;
  case 3:
    return [view.layer isKindOfClass:CAMetalLayer.class] ? view.layer.opaque
                                                         : -1;
  case 4:
    return effect &&
           [window.contentView.subviews indexOfObject:effect] <
               [window.contentView.subviews indexOfObject:view] &&
           effect.material == NSVisualEffectMaterialUnderWindowBackground &&
           effect.blendingMode == NSVisualEffectBlendingModeBehindWindow &&
           effect.state == NSVisualEffectStateFollowsWindowActiveState;
  case 5:
    return effect &&
           NSEqualSizes(effect.frame.size, window.contentView.bounds.size);
  default:
    return -1;
  }
}
