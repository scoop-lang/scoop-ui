#import <AppKit/AppKit.h>
#include <stdbool.h>
#include <stdint.h>

bool scoop_markdown_open_web(const uint8_t *bytes, int64_t length) {
  @autoreleasepool {
    NSString *value = [[NSString alloc] initWithBytes:bytes length:(NSUInteger)length
                                             encoding:NSUTF8StringEncoding];
    NSURL *url = value ? [NSURL URLWithString:value] : nil;
    return url && [NSWorkspace.sharedWorkspace openURL:url];
  }
}
