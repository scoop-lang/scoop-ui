#import <AppKit/AppKit.h>

void scoop_window_test_activate_window(void *pointer) {
  NSWindow *window = (__bridge NSWindow *)pointer;
  [NSApp activateIgnoringOtherApps:YES];
  [window makeKeyAndOrderFront:nil];
}
