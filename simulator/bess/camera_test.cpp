// Host test for camera scanning: the barcode reader on camera-like pictures (UPC-A, EAN-13,
// Code 128, QR; turned, blurred, noisy, small), the preview turning, and CameraFeed's path
// from frame to scanner queue with repeat suppression. From repo root: make -C simulator/bess test
#include "BitMatrix.h"
#include "CameraFeed.h"
#include "CameraView.h"
#include "CodeReader.h"
#include "Config.h"
#include "Ean13.h"
#include "MultiFormatWriter.h"
#include "Platform.h"
#include "Scanner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

namespace {
int g_failures = 0;
#define CHECK(cond, ...)                                       \
  do {                                                         \
    if (!(cond)) {                                             \
      ++g_failures;                                            \
      printf("FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond);   \
      printf(__VA_ARGS__);                                     \
      printf("\n");                                            \
    }                                                          \
  } while (0)

uint32_t                 g_now = 0;
std::vector<std::string> g_injected;

using Frame = std::vector<uint16_t>;
constexpr int FW = 800, FH = 640;

uint16_t grey(int v) { v = v < 0 ? 0 : v > 255 ? 255 : v; return uint16_t(((v >> 3) << 11) | ((v >> 2) << 5) | (v >> 3)); }

// A code from ZXing's own writer, `scale` px a module, pasted on noisy paper
Frame paste(ZXing::BarcodeFormat format, const std::string& text, int w, int h, int barHeight = 0) {
  Frame f(size_t(FW) * FH);
  uint32_t seed = 7;
  for (auto& p : f) { seed = seed * 1664525u + 1013904223u; p = grey(150 + int(seed >> 28) - 8); }
  const ZXing::BitMatrix bm = ZXing::MultiFormatWriter(format).setMargin(10).encode(text, w, barHeight ? barHeight : h);
  const int x0 = (FW - bm.width()) / 2, y0 = (FH - bm.height()) / 2;
  for (int y = 0; y < bm.height(); ++y)
    for (int x = 0; x < bm.width(); ++x) f[size_t(y0 + y) * FW + x0 + x] = grey(bm.get(x, y) ? 25 : 235);
  return f;
}

Frame ean(const std::string& code13, int module, int rotationCW) {   // drawn upright, then turned
  const bool swap = rotationCW == 90 || rotationCW == 270;
  const int  uw = swap ? FH : FW, uh = swap ? FW : FH;
  Frame u(size_t(uw) * uh), f(size_t(FW) * FH);
  Ean13::draw(u.data(), uw, uh, code13, module, 3);
  CameraView::preview(u.data(), uw, uh, uw, rotationCW, f.data(), FW, FH);
  return f;
}

void blur(Frame& f) {   // a soft focus: 3x3 box
  Frame o = f;
  for (int y = 1; y < FH - 1; ++y)
    for (int x = 1; x < FW - 1; ++x) {
      int s = 0;
      for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) s += (f[size_t(y + dy) * FW + x + dx] >> 5) & 63;
      o[size_t(y) * FW + x] = grey(s * 255 / (9 * 63));
    }
  f = o;
}

std::vector<std::string> read(const Frame& f) {
  std::vector<uint8_t> luma(size_t(FW) * FH);
  CameraView::luma(f.data(), FW, FH, FW, luma.data());
  return CodeReader::read(luma.data(), FW, FH, FW);
}

bool has(const std::vector<std::string>& v, const std::string& s) {
  for (const auto& x : v) if (x == s) return true;
  return false;
}
}  // namespace

uint32_t    Platform::millis() { return g_now; }
void*       Platform::allocLarge(size_t n) { return malloc(n); }
void        Platform::freeLarge(void* p) { free(p); }
void        Platform::log(const char*, const char*, ...) {}
void        Scanner::inject(const std::string& code) { g_injected.push_back(code); }

int main() {
  // UPC-A (the fixture items) and EAN-13, any way round, sharp and soft
  for (int rot : {0, 90, 180, 270}) {
    auto r = read(ean("0012345678905", 4, rot));
    CHECK(has(r, "012345678905"), "UPC-A turned %d: got %zu codes%s%s", rot, r.size(), r.empty() ? "" : " first ", r.empty() ? "" : r[0].c_str());
  }
  {
    Frame f = ean("4006381333931", 3, 90);
    blur(f);
    CHECK(has(read(f), "4006381333931"), "EAN-13 soft focus");
  }
  CHECK(has(read(ean("0036000291452", 2, 0)), "036000291452"), "UPC-A at 2 px a bar (far away)");

  // Code 128 and QR from ZXing's writer
  CHECK(has(read(paste(ZXing::BarcodeFormat::Code128, "AVTF-CAM_01", 500, 0, 140)), "AVTF-CAM_01"), "Code 128");
  CHECK(has(read(paste(ZXing::BarcodeFormat::QRCode, "AVTF-TRIPOD-07", 300, 300)), "AVTF-TRIPOD-07"), "QR");
  {
    Frame f = paste(ZXing::BarcodeFormat::QRCode, "https://example.com/item/42", 220, 220);
    blur(f);
    CHECK(has(read(f), "https://example.com/item/42"), "small soft QR");
  }
  // Nothing there: nothing read
  {
    Frame f(size_t(FW) * FH, grey(140));
    CHECK(read(f).empty(), "blank picture");
  }

  // Preview turning: a 3x2 picture turned 90 degrees clockwise into 2x3
  {
    const uint16_t in[6] = {1, 2, 3, 4, 5, 6};   // rows: 1 2 3 / 4 5 6
    uint16_t out[6];
    CameraView::preview(in, 3, 2, 3, 90, out, 2, 3);
    const uint16_t want[6] = {4, 1, 5, 2, 6, 3};
    bool ok = true;
    for (int i = 0; i < 6; ++i) ok = ok && out[i] == want[i];
    CHECK(ok, "turned 90: %d %d / %d %d / %d %d", out[0], out[1], out[2], out[3], out[4], out[5]);
    CHECK(CameraView::uprightRotation(180, 270) == 270 && CameraView::uprightRotation(180, 0) == 180, "upright");
  }
  {
    uint16_t w = 0xFFFF;
    uint8_t  y;
    CameraView::luma(&w, 1, 1, 1, &y);
    CHECK(y == 255, "white is 255, got %d", y);
  }

  // CameraFeed: preview always; a code is read only after the shutter, once per press
  CHECK(CameraFeed::start(640, 512, 0), "start");
  const Frame upc = ean("0012345678905", 4, 0);
  auto frames = [&](const Frame& f, int n) {
    for (int i = 0; i < n; ++i) {
      g_now += 100;
      CameraFeed::onFrame(f.data(), FW, FH, FW);
      CameraFeed::decodeOnce();
    }
  };
  frames(upc, 10);                               // in view, no press: nothing scanned
  CHECK(g_injected.empty(), "no scan without the button, got %zu", g_injected.size());
  uint32_t seq = 0;
  CHECK(CameraFeed::acquire(seq) != nullptr && seq > 0, "preview ready");
  CHECK(CameraFeed::acquire(seq) == nullptr, "no newer preview");
  CameraFeed::release();

  std::string code;
  uint32_t    st = 0;
  CameraFeed::scan();
  CHECK(CameraFeed::scanState(st, code) == CameraFeed::ScanState::Looking, "looking");
  frames(upc, 10);                               // a second more in view after the press
  CHECK(g_injected.size() == 1 && g_injected[0] == "012345678905", "one scan per press, got %zu", g_injected.size());
  CHECK(CameraFeed::scanState(st, code) == CameraFeed::ScanState::Found && code == "012345678905", "found");

  const Frame blank(size_t(FW) * FH, grey(140));
  CameraFeed::scan();
  frames(blank, 25);                             // 2.5 s of nothing
  CHECK(CameraFeed::scanState(st, code) == CameraFeed::ScanState::Missed, "missed after the window");
  CHECK(g_injected.size() == 1, "nothing added");

  const Frame other = ean("0036000291452", 4, 90);
  CameraFeed::scan();
  frames(other, 3);
  CHECK(g_injected.size() == 2 && g_injected.back() == "036000291452", "next press, next item");
  CameraFeed::stop();

  printf(g_failures ? "%d FAILED\n" : "camera_test: all passed\n", g_failures);
  return g_failures ? 1 : 0;
}
