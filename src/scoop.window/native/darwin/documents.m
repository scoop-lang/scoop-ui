#include "../dialogs.h"
#import <AppKit/AppKit.h>
#include <string.h>

void *scoop_window_recent_documents(void) {
  @autoreleasepool {
    NSMutableArray<NSData *> *paths = [NSMutableArray new];
    for (NSURL *url in NSDocumentController.sharedDocumentController.recentDocumentURLs) {
      const char *path = url.isFileURL ? url.fileSystemRepresentation : NULL;
      if (path && *path)
        [paths addObject:[NSData dataWithBytes:path length:strlen(path)]];
    }
    return (__bridge_retained void *)paths;
  }
}

int64_t scoop_window_recent_count(void *pointer) {
  return (int64_t)[(__bridge NSArray *)pointer count];
}

SWFilePath scoop_window_recent_path(void *pointer, int64_t index) {
  NSData *path = ((__bridge NSArray<NSData *> *)pointer)[(NSUInteger)index];
  return (SWFilePath){path.bytes, (int64_t)path.length};
}

void scoop_window_recent_release(void *pointer) {
  CFRelease(pointer);
}

void scoop_window_recent_clear(void) {
  [NSDocumentController.sharedDocumentController clearRecentDocuments:nil];
}

int64_t scoop_window_recent_note(const uint8_t *bytes, int64_t length) {
  @autoreleasepool {
    if (!bytes || length <= 0 || memchr(bytes, 0, (size_t)length))
      return 0;
    NSString *path = [NSFileManager.defaultManager
        stringWithFileSystemRepresentation:(const char *)bytes
                                    length:(NSUInteger)length];
    if (!path)
      return 0;
    NSURL *url = [NSURL fileURLWithPath:path isDirectory:NO].URLByStandardizingPath;
    [NSDocumentController.sharedDocumentController noteNewRecentDocumentURL:url];
    return 1;
  }
}
