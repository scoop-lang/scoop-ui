#import "../panel.m"

static int callbacks;
static int last;

static int32_t received(void *context, int32_t code) {
    if (context != &callbacks || !NSThread.isMainThread) abort();
    callbacks++;
    last = code;
    return 1;
}

static void check(BOOL ok, const char *message) {
    if (ok) return;
    fprintf(stderr, "FAIL %s (count=%d, last=%d)\n", message, callbacks, last);
    exit(1);
}

@interface PrintProbe : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow *window;
@end

@implementation PrintProbe
- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session
      options:(UISceneConnectionOptions *)options {
    (void)session;
    (void)options;
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
    self.window.rootViewController = [UIViewController new];
    [self.window makeKeyAndVisible];
}

- (int64_t)open:(double)x {
    UIView *content = self.window.rootViewController.view;
    NSMutableData *data = NSMutableData.data;
    UIGraphicsBeginPDFContextToData(data, CGRectMake(0, 0, 180, 240), nil);
    UIGraphicsBeginPDFPage();
    UIRectFill(CGRectMake(10, 10, 20, 20));
    UIGraphicsEndPDFContext();
    return scoop_ios_print_present((__bridge void *)self.window, (__bridge void *)content,
                                    data.bytes, data.length, "Cancel only", 1, x, 20, 20, 20,
                                    received, &callbacks);
}

- (void)sceneDidBecomeActive:(UIScene *)scene {
    static BOOL ran;
    if (ran) return;
    ran = YES;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
        if (self.window.traitCollection.userInterfaceIdiom == UIUserInterfaceIdiomPad)
            check([self open:-500.0] == -2 && callbacks == 0, "outside anchor");
        int64_t first = [self open:20.0];
        fprintf(stderr, "present result %lld\n", (long long)first);
        check(first > 0 && [self open:20.0] == -1, "exclusive presentation");
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
            check(active && callbacks == 0 && active.parent.presentedViewController, "visible panel");
            scoop_ios_print_cancel(first);
            scoop_ios_print_cancel(first);
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
                check(callbacks == 1 && last == 4 && !active, "cancel exactly once");
                int64_t second = [self open:20.0];
                check(second > first, "present again");
                scoop_ios_print_cancel(first);
                check(callbacks == 1 && active, "ignore stale cancellation");
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
                    [NSNotificationCenter.defaultCenter postNotificationName:UISceneDidDisconnectNotification
                                                                     object:scene];
                    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
                        check(callbacks == 2 && last == 4 && !active, "disconnect");
                        puts("PASS UIKit print panel without submission");
                        fflush(stdout);
                        exit(0);
                    });
                });
            });
        });
    });
}
@end

@interface ProbeApp : UIResponder <UIApplicationDelegate>
@end
@implementation ProbeApp
@end

int main(int argc, char **argv) {
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass(ProbeApp.class));
    }
}
