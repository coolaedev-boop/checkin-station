#import <Cocoa/Cocoa.h>
#import <ImageIO/ImageIO.h>

#include "display_test.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>

#if LVGL_VERSION_MAJOR != 9 || LVGL_VERSION_MINOR != 5 || LVGL_VERSION_PATCH != 0
#error Build the simulator with the pinned LVGL 9.5.0 release.
#endif

namespace {
constexpr int width = 1280;
constexpr int height = 720;
alignas(64) std::array<uint32_t, width * height> pixels;
lv_indev_t* pointer;
terminal::DisplayTest diagnostic;
lv_point_t location{};
bool pressed = false;
unsigned flushes = 0;

void initialize() {
    lv_init();
    auto* display = lv_display_create(width, height);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_buffers(display, pixels.data(), nullptr, sizeof(pixels), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, [](lv_display_t* d, const lv_area_t*, uint8_t*) {
        ++flushes;
        lv_display_flush_ready(d);
    });
    pointer = lv_indev_create();
    lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_display(pointer, display);
    lv_indev_set_read_cb(pointer, [](lv_indev_t*, lv_indev_data_t* data) {
        data->point = location;
        data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    });
    diagnostic.mount(lv_screen_active());
    lv_refr_now(display);
}

void sendPointer(int x, int y, bool down) {
    location = {std::clamp(x, 0, width - 1), std::clamp(y, 0, height - 1)};
    pressed = down;
    lv_indev_read(pointer);
}

CGImageRef frameImage() {
    auto space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto data = CFDataCreate(nullptr, reinterpret_cast<const UInt8*>(pixels.data()), sizeof(pixels));
    auto provider = CGDataProviderCreateWithCFData(data);
    auto image = CGImageCreate(width, height, 8, 32, width * 4, space,
                               kCGBitmapByteOrder32Little | static_cast<CGBitmapInfo>(kCGImageAlphaNoneSkipFirst),
                               provider, nullptr, false, kCGRenderingIntentDefault);
    CGDataProviderRelease(provider);
    CFRelease(data);
    CGColorSpaceRelease(space);
    return image;
}

bool capture(NSURL* url) {
    auto dest = CGImageDestinationCreateWithURL((__bridge CFURLRef)url, CFSTR("public.png"), 1, nullptr);
    if (!dest) return false;
    auto image = frameImage();
    CGImageDestinationAddImage(dest, image, nullptr);
    bool ok = CGImageDestinationFinalize(dest);
    CGImageRelease(image);
    CFRelease(dest);
    return ok;
}

int smokeTest(const char* filename) {
    const unsigned expected[] = {0xff0000, 0x00ff00, 0x0000ff};
    for (int i = 0; i < 3; ++i) {
        if ((pixels[160 * width + 55 + i * 64] & 0xffffff) != expected[i]) {
            std::fprintf(stderr, "Incorrect RGB patch %d\n", i);
            return 1;
        }
    }
    const lv_point_t points[] = {{0, 0}, {width - 1, 0}, {0, height - 1},
                                 {width - 1, height - 1}, {width / 2, height / 2}};
    unsigned count = 0;
    for (const auto p : points) {
        sendPointer(p.x, p.y, true);
        sendPointer(p.x, p.y, false);
        const auto sample = diagnostic.sample();
        if (sample.presses != ++count || sample.point.x != p.x || sample.point.y != p.y) {
            std::fprintf(stderr, "Pointer check failed at %d,%d\n", p.x, p.y);
            return 1;
        }
    }
    sendPointer(500, 300, true);
    sendPointer(550, 320, true);
    auto dragged = diagnostic.sample();
    sendPointer(550, 320, false);
    if (dragged.presses != count + 1 || dragged.point.x != 550 || dragged.point.y != 320) {
        std::fprintf(stderr, "Drag must move the pointer without adding a press\n");
        return 1;
    }
    lv_refr_now(nullptr);
    if (!capture([NSURL fileURLWithPath:[NSString stringWithUTF8String:filename]])) {
        std::fprintf(stderr, "Could not write PNG to %s\n", filename);
        return 1;
    }
    std::printf("1280x720 RGB patches and pointer corner, center and drag checks passed. Captured %s\n", filename);
    return 0;
}
}

@interface DiagnosticView : NSView
@end

@implementation DiagnosticView
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (void)keyDown:(NSEvent*)event {
    if (![event.charactersIgnoringModifiers.lowercaseString isEqualToString:@"s"]) {
        [super keyDown:event];
        return;
    }
    NSSavePanel* panel = [NSSavePanel savePanel];
    panel.nameFieldStringValue = @"rev-d-display.png";
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse result) {
        if (result == NSModalResponseOK && !capture(panel.URL)) NSBeep();
    }];
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    auto image = frameImage();
    NSImage* frame = [[NSImage alloc] initWithCGImage:image size:NSMakeSize(width, height)];
    [frame drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationCopy
             fraction:1 respectFlipped:YES hints:nil];
    CGImageRelease(image);
}
- (void)updatePointer:(NSEvent*)event down:(BOOL)down {
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    sendPointer(static_cast<int>(p.x * width / self.bounds.size.width),
                static_cast<int>(p.y * height / self.bounds.size.height), down);
}
- (void)mouseDown:(NSEvent*)event { [self updatePointer:event down:YES]; }
- (void)mouseDragged:(NSEvent*)event { [self updatePointer:event down:YES]; }
- (void)mouseUp:(NSEvent*)event { [self updatePointer:event down:NO]; }
@end

@interface WindowDelegate : NSObject <NSWindowDelegate>
@end
@implementation WindowDelegate
- (void)windowWillClose:(NSNotification*)notification {
    (void)notification;
    [NSApp terminate:nil];
}
@end

int main(int argc, char** argv) {
    @autoreleasepool {
        initialize();
        if (argc == 3 && std::strcmp(argv[1], "--test") == 0) return smokeTest(argv[2]);
        if (argc != 1) {
            std::fprintf(stderr, "Usage: rev-d-sim [--test output.png]\n");
            return 2;
        }
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        auto frame = NSMakeRect(0, 0, 960, 540);
        NSWindow* window = [[NSWindow alloc] initWithContentRect:frame
                            styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable
                            backing:NSBackingStoreBuffered defer:NO];
        window.contentAspectRatio = NSMakeSize(width, height);
        window.title = @"Rev D display diagnostics";
        DiagnosticView* view = [[DiagnosticView alloc] initWithFrame:frame];
        window.contentView = view;
        [window makeFirstResponder:view];
        __attribute__((objc_precise_lifetime)) WindowDelegate* delegate = [WindowDelegate new];
        window.delegate = delegate;
        [window center];
        [window makeKeyAndOrderFront:nil];
        [NSApp activateIgnoringOtherApps:YES];

        using namespace std::chrono;
        lv_tick_set_cb([]() -> uint32_t {
            return static_cast<uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
        });
        [NSTimer scheduledTimerWithTimeInterval:1.0 / 60 repeats:YES block:^(NSTimer*) {
            auto previous = flushes;
            lv_timer_handler();
            if (previous != flushes) view.needsDisplay = YES;
        }];
        [NSApp run];
    }
    return 0;
}
