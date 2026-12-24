#import "../panel.m"

// A noninteractive save-only PDFKit operation. No system print queue is selected.
static PDFPage *solidPage(NSColor *color) {
    NSImage *image = [NSImage imageWithSize:NSMakeSize(200, 300) flipped:NO
                            drawingHandler:^BOOL(NSRect area) {
        [color setFill];
        NSRectFill(area);
        return YES;
    }];
    return [[PDFPage alloc] initWithImage:image];
}

static BOOL isBlue(PDFPage *page) {
    NSImage *image = [page thumbnailOfSize:NSMakeSize(100, 100) forBox:kPDFDisplayBoxMediaBox];
    NSBitmapImageRep *rep = [NSBitmapImageRep imageRepWithData:image.TIFFRepresentation];
    NSColor *center = [rep colorAtX:rep.pixelsWide / 2 y:rep.pixelsHigh / 2];
    NSColor *rgb = [center colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
    return rgb.blueComponent > 0.8 && rgb.redComponent < 0.2;
}

static BOOL verify(PDFDocument *doc, BOOL all) {
    NSURL *base = [NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES];
    NSURL *target = [[base URLByAppendingPathComponent:NSUUID.UUID.UUIDString]
                     URLByAppendingPathExtension:@"pdf"];
    NSPrintInfo *settings = [NSPrintInfo.sharedPrintInfo copy];
    settings.jobDisposition = NSPrintSaveJob;
    settings.dictionary[NSPrintJobSavingURL] = target;
    settings.dictionary[NSPrintAllPages] = @(all);
    settings.dictionary[NSPrintFirstPage] = all ? @1 : @2;
    settings.dictionary[NSPrintLastPage] = @2;
    NSPrintOperation *op = printPDF(doc, settings);
    op.showsPrintPanel = NO;
    op.showsProgressPanel = NO;
    if (![op.printInfo.jobDisposition isEqualToString:NSPrintSaveJob] ||
        ![op.printInfo.dictionary[NSPrintJobSavingURL] isEqual:target]) return NO;
    @try {
        if (![op runOperation]) return NO;
        PDFDocument *output = [[PDFDocument alloc] initWithURL:target];
        NSUInteger count = all ? 2 : 1;
        return output.pageCount == count &&
               (!all || !isBlue([output pageAtIndex:0])) &&
               isBlue([output pageAtIndex:count - 1]);
    } @finally {
        [NSFileManager.defaultManager removeItemAtURL:target error:nil];
    }
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        PDFDocument *test = [PDFDocument new];
        [test insertPage:solidPage(NSColor.redColor) atIndex:0];
        [test insertPage:solidPage(NSColor.blueColor) atIndex:1];
        PDFDocument *source = [[PDFDocument alloc] initWithData:test.dataRepresentation];
        if (!verify(source, YES) || !verify(source, NO)) return 1;
        puts("PASS all pages and second page only");
    }
    return 0;
}
