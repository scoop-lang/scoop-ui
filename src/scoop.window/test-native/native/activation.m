#import <AppKit/AppKit.h>

void scoop_window_test_activate_window(void *pointer) {
  NSWindow *window = (__bridge NSWindow *)pointer;
  [NSApp activateIgnoringOtherApps:YES];
  [window makeKeyAndOrderFront:nil];
}

void scoop_window_test_open_files(void) {
  [NSApp.delegate application:NSApp
                     openURLs:@[
                       [NSURL fileURLWithPath:@"/tmp/A B.docx"],
                       [NSURL URLWithString:@"https://example.invalid/ignored"],
                       [NSURL fileURLWithPath:@"/tmp/文档.xlsx"]
                     ]];
}

int32_t scoop_window_test_reopen(int32_t visible) {
  return [NSApp.delegate applicationShouldHandleReopen:NSApp
                                    hasVisibleWindows:visible != 0];
}
