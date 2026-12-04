// v2026.2 app on macOS: the real UI and app logic over simulated services.
//
//   bess-sim                 window; click to touch, type a barcode + Return to scan
//   bess-sim --shots <dir>   headless: walks every screen and saves PNGs (deterministic clock)
#import <Cocoa/Cocoa.h>
#import <ImageIO/ImageIO.h>

#include "Boot.h"
#include "Photos.h"
#include "Platform.h"
#include "Scanner.h"
#include "Screens.h"
#include "Session.h"
#include "Ui.h"
#include "lvgl.h"
#include "Device.h"
#include "Display.h"
#include "Rotation.h"
#include "sim.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

namespace {
constexpr int PIXELS = 1280 * 720;                // either way up
int W = 1280, H = 720;                            // the current orientation (Display::setOrientation)
alignas(64) uint16_t g_fb[PIXELS];
NSWindow* g_window = nil;
lv_indev_t* g_pointer = nullptr;
lv_point_t  g_point{};
bool        g_pressed = false;
unsigned    g_flushes = 0;

void initDisplay() {
  lv_init();
  lv_tick_set_cb([]() -> uint32_t { return Sim::now.load(); });
  lv_display_t* d = lv_display_create(W, H);
  lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(d, g_fb, nullptr, sizeof(g_fb), LV_DISPLAY_RENDER_MODE_DIRECT);
  lv_display_set_flush_cb(d, [](lv_display_t* disp, const lv_area_t*, uint8_t*) {
    ++g_flushes;
    lv_display_flush_ready(disp);
  });
  g_pointer = lv_indev_create();
  lv_indev_set_type(g_pointer, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(g_pointer, [](lv_indev_t*, lv_indev_data_t* data) {
    data->point = g_point;
    data->state = g_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  });
}

CGImageRef frameImage() {
  static uint32_t rgb[PIXELS];
  for (int i = 0; i < W * H; ++i) {
    const uint16_t c = g_fb[i];
    const uint32_t r = ((c >> 11) & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
    rgb[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
  }
  CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  CFDataRef data = CFDataCreate(nullptr, reinterpret_cast<const UInt8*>(rgb), sizeof(rgb));
  CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
  CGImageRef image = CGImageCreate(W, H, 8, 32, W * 4, space,
                                   kCGBitmapByteOrder32Little | static_cast<CGBitmapInfo>(kCGImageAlphaNoneSkipFirst),
                                   provider, nullptr, false, kCGRenderingIntentDefault);
  CGDataProviderRelease(provider);
  CFRelease(data);
  CGColorSpaceRelease(space);
  return image;
}

bool savePng(const std::string& path) {
  NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
  CGImageDestinationRef dest = CGImageDestinationCreateWithURL((__bridge CFURLRef)url, CFSTR("public.png"), 1, nullptr);
  if (!dest) return false;
  CGImageRef image = frameImage();
  CGImageDestinationAddImage(dest, image, nullptr);
  const bool ok = CGImageDestinationFinalize(dest);
  CGImageRelease(image);
  CFRelease(dest);
  return ok;
}

void step(uint32_t ms);
}  // namespace

// The simulator shows every orientation upright (a flipped one is laid out like its plain one).
bool Display::setOrientation(Orientation o) {
  lv_display_t* d = lv_display_get_default();
  W = isPortrait(o) ? 720 : 1280;
  H = isPortrait(o) ? 1280 : 720;
  lv_display_set_resolution(d, W, H);
  lv_display_set_buffers(d, g_fb, nullptr, sizeof(g_fb), LV_DISPLAY_RENDER_MODE_DIRECT);
  lv_obj_invalidate(lv_screen_active());
  if (g_window) {
    const int w = W, h = H;
    dispatch_async(dispatch_get_main_queue(), ^{
      g_window.contentAspectRatio = NSMakeSize(w, h);
      const CGFloat scale = g_window.contentView.bounds.size.width / CGFloat(h);   // keep the long side's scale
      [g_window setContentSize:NSMakeSize(w * scale, h * scale)];
    });
  }
  return true;
}

namespace {
void step(uint32_t ms) {                       // advance the simulated clock, running LVGL every 5 ms
  for (uint32_t t = 0; t < ms; t += 5) {
    Sim::now += 5;
    lv_timer_handler();
  }
}

void tap(int x, int y) {
  g_point = {x, y};
  g_pressed = true;
  step(60);
  g_pressed = false;
  step(60);
}

// Every screen, in the orientation given; then the screen turns with the keyboard open, to
// check a rebuild keeps what was typed.
int shots(const std::string& dir, bool portrait) {
  if (portrait) Rotation::setMode(RotationMode::Portrait);   // saved: Ui::begin starts that way
  std::thread boot(Boot::run);
  Ui::begin();
  step(400);
  savePng(dir + "/01_loading.png");
  boot.join();
  step(1500);                                  // loading screen's minimum time, then Sign In
  savePng(dir + "/02_signin.png");
  if (portrait) tap(168, 274);                 // class 2A
  else tap(334, 265);
  savePng(dir + "/03_signin_class.png");

  Session::signOn({"2A", "Ava Thompson", "Film Club"});
  Nav::signedOn();
  Scanner::simulateScan("036000291452");       // a return
  step(100);
  savePng(dir + "/04_checkin.png");
  CameraScreen::open();                        // the simulated camera sees 012345678905
  auto camFrames = [] {                        // frames arrive in real time
    for (int i = 0; i < 12; ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      step(30);
    }
  };
  camFrames();
  savePng(dir + "/04b_camera.png");
  if (portrait) tap(360, 1150);                // the shutter
  else tap(1140, 440);
  camFrames();
  savePng(dir + "/04c_camera_scanned.png");
  CameraScreen::close();
  step(100);
  savePng(dir + "/04d_checkin_after_camera.png");

  Nav::go(ScreenId::CheckOut);
  Scanner::simulateScan("012345678912");
  Scanner::simulateScan("012345678905");       // has a photo
  step(3200);                                  // let the toasts expire
  savePng(dir + "/05_checkout.png");

  Nav::go(ScreenId::Settings);                 // -> PIN
  if (portrait) { tap(190, 470); tap(360, 470); }   // 1, 2
  else { tap(852, 152); tap(968, 152); }
  step(50);
  savePng(dir + "/06_pin.png");
  Nav::unlockSettings();
  step(1100);
  savePng(dir + "/07_settings.png");
  Power::setLowPower(true);
  step(1100);
  savePng(dir + "/07b_settings_low_power.png");
  Power::setLowPower(false);
  step(1100);
  Nav::go(ScreenId::Bluetooth);
  BluetoothScreen::refreshList();
  step(100);
  savePng(dir + "/08_bluetooth.png");
  Nav::go(ScreenId::Wifi);
  step(1100);
  savePng(dir + "/09_wifi.png");
  TextEntry::open("Password for School-Staff", "Password", true, 64, nullptr);
  TextEntry::setText("hunter2");
  step(50);
  savePng(dir + "/10_keyboard.png");
  Rotation::setMode(portrait ? RotationMode::Landscape : RotationMode::Portrait);   // turn with it open
  step(700);
  savePng(dir + "/10b_keyboard_turned.png");
  TextEntry::close();
  Rotation::setMode(portrait ? RotationMode::Portrait : RotationMode::Landscape);
  step(700);
  Nav::go(ScreenId::CheckOut);
  Nav::logOut();                               // cart has two items: asks first
  step(50);
  savePng(dir + "/11_logout_dialog.png");
  Chrome::closeConfirm();
  step(50);
  Chrome::openStatusPanel();                   // tap on the top-right icons
  step(50);
  savePng(dir + "/12_status_panel.png");
  Chrome::closeStatusPanel();
  step(50);
  Sim::batteryVolts = 4.10f;                   // plugged in: the charger's push on the cell
  for (int i = 0; i < 40; ++i) {               // ~40 s for the power task to see the jump
    step(1000);
    std::this_thread::sleep_for(std::chrono::milliseconds(3));
  }
  Chrome::openStatusPanel();
  step(50);
  savePng(dir + "/12b_status_charging.png");
  Chrome::closeStatusPanel();
  Sim::batteryVolts = 3.95f;
  step(50);
  DeadBatteryScreen::show(false);              // too low to start
  step(50);
  savePng(dir + "/13_battery_dead.png");
  DeadBatteryScreen::show(true);               // ...charger plugged in
  step(50);
  savePng(dir + "/13b_battery_dead_charging.png");

  std::printf("saved 21 screens to %s\n", dir.c_str());
  for (const std::string& e : Sim::events) std::printf("  cloud: %s\n", e.c_str());
  return 0;
}
}  // namespace

// ---- Photos: ImageIO decodes JPEG (and anything else) to RGB565 --------------------------
bool Photos::decodeJpeg(const std::string& path, uint16_t** pixels, int32_t* w, int32_t* h) {
  NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path.c_str()]];
  CGImageSourceRef src = CGImageSourceCreateWithURL((__bridge CFURLRef)url, nullptr);
  if (!src) return false;
  CGImageRef img = CGImageSourceCreateImageAtIndex(src, 0, nullptr);
  CFRelease(src);
  if (!img) return false;
  const size_t iw = CGImageGetWidth(img), ih = CGImageGetHeight(img);
  std::vector<uint32_t> rgba(iw * ih);
  CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  CGContextRef ctx = CGBitmapContextCreate(rgba.data(), iw, ih, 8, iw * 4, space,
                                           kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little);
  CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
  CGContextFillRect(ctx, CGRectMake(0, 0, iw, ih));
  CGContextDrawImage(ctx, CGRectMake(0, 0, iw, ih), img);
  CGContextRelease(ctx);
  CGColorSpaceRelease(space);
  CGImageRelease(img);
  auto* out = static_cast<uint16_t*>(Platform::allocLarge(iw * ih * 2));
  for (size_t i = 0; i < iw * ih; ++i) {
    const uint32_t c = rgba[i];
    out[i] = uint16_t((((c >> 16) & 0xF8) << 8) | (((c >> 8) & 0xFC) << 3) | ((c & 0xFF) >> 3));
  }
  *pixels = out;
  *w = static_cast<int32_t>(iw);
  *h = static_cast<int32_t>(ih);
  return true;
}

@interface SimView : NSView
@property(nonatomic) NSMutableString* typed;
@end

@implementation SimView
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (void)drawRect:(NSRect)dirty {
  (void)dirty;
  CGImageRef image = frameImage();
  NSImage* frame = [[NSImage alloc] initWithCGImage:image size:NSMakeSize(W, H)];
  [frame drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationCopy fraction:1 respectFlipped:YES hints:nil];
  CGImageRelease(image);
}
- (void)pointer:(NSEvent*)e down:(BOOL)down {
  NSPoint p = [self convertPoint:e.locationInWindow fromView:nil];
  g_point = {std::clamp(int(p.x * W / self.bounds.size.width), 0, W - 1), std::clamp(int(p.y * H / self.bounds.size.height), 0, H - 1)};
  g_pressed = down;
}
- (void)mouseDown:(NSEvent*)e { [self pointer:e down:YES]; }
- (void)mouseDragged:(NSEvent*)e { [self pointer:e down:YES]; }
- (void)mouseUp:(NSEvent*)e { [self pointer:e down:NO]; }
- (void)keyDown:(NSEvent*)e {                 // type a barcode, Return = scan
  if (!self.typed) self.typed = [NSMutableString new];
  NSString* s = e.characters;
  if ([s isEqualToString:@"\t"]) {           // Tab: next orientation, like Settings > Screen > Change
    Rotation::setMode(RotationMode((int(Rotation::mode()) + 1) % int(RotationMode::Count)));
    return;
  }
  if ([s isEqualToString:@"\r"]) {
    if (self.typed.length) Scanner::simulateScan(self.typed.UTF8String);
    [self.typed setString:@""];
  } else {
    [self.typed appendString:s];
  }
}
@end

int main(int argc, char** argv) {
  @autoreleasepool {
    const std::string exe = argv[0];
    Sim::dataDir = exe.substr(0, exe.find_last_of('/')) + "/data";
    initDisplay();
    if (argc == 3 && std::string(argv[1]) == "--shots") return shots(argv[2], false);
    if (argc == 3 && std::string(argv[1]) == "--shots-portrait") return shots(argv[2], true);

    std::thread(Boot::run).detach();
    Ui::begin();
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    NSRect frame = NSMakeRect(0, 0, 1280, 720);
    NSWindow* window = [[NSWindow alloc] initWithContentRect:frame
                                                   styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable
                                                     backing:NSBackingStoreBuffered defer:NO];
    window.contentAspectRatio = NSMakeSize(W, H);
    window.title = @"AVTF B.E.S.T. v2026.2 (simulator)";
    SimView* view = [[SimView alloc] initWithFrame:frame];
    window.contentView = view;
    g_window = window;
    [window makeFirstResponder:view];
    [window center];
    [window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
    const auto start = std::chrono::steady_clock::now();
    [NSTimer scheduledTimerWithTimeInterval:1.0 / 120 repeats:YES block:^(NSTimer*) {
      Sim::now = uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count());
      const unsigned before = g_flushes;
      lv_timer_handler();
      if (before != g_flushes) view.needsDisplay = YES;
    }];
    [[NSNotificationCenter defaultCenter] addObserverForName:NSWindowWillCloseNotification object:window queue:nil
                                                  usingBlock:^(NSNotification*) { [NSApp terminate:nil]; }];
    [NSApp run];
  }
  return 0;
}
