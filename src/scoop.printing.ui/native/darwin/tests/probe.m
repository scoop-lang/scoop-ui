// Open a PDFKit sheet and cancel it. No confirmation action or printer selection is sent.
#import "../panel.m"

static int count;
static int outcome;

static int32_t finished(void *context, int32_t code) {
    if (context != &count || !NSThread.isMainThread) abort();
    ++count;
    outcome = code;
    return 1;
}

static void require(BOOL ok, const char *message) {
    if (!ok) {
        fprintf(stderr, "%s (notifications=%d, result=%d)\n", message, count, outcome);
        exit(1);
    }
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 600, 500)
                                                       styleMask:NSWindowStyleMaskTitled
                                                         backing:NSBackingStoreBuffered defer:NO];
        window.title = @"Scoop – cancel only";
        [window orderBack:nil];
        [window orderFront:nil];
        NSData *data = [window.contentView dataWithPDFInsideRect:NSMakeRect(0, 0, 48, 64)];
        require(data.length > 0, "PDF creation");
        dispatch_async(dispatch_get_main_queue(), ^{
            void *handle = scoop_print_panel_begin((__bridge void *)window, data.bytes, data.length,
                                                   "Cancellation test", finished, &count);
            require(handle != NULL, "no operation");
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
                require(window.attachedSheet && !count, "no active sheet");
                require(!scoop_print_panel_begin((__bridge void *)window, data.bytes, data.length,
                                                 "Busy", finished, &count), "duplicate operation");
                scoop_print_panel_cancel(handle);
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
                    require(count == 1 && !window.attachedSheet, "sheet did not close exactly once");
                    require(outcome == 4 || outcome == 5, "unexpected success");
                    scoop_print_panel_release(handle);
                    printf("PASS PDFKit sheet (result=%d)\n", outcome);
                    exit(0);
                });
            });
        });
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 12 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
            require(NO, "sheet timeout");
        });
        [NSApp run];
    }
    return 1;
}
