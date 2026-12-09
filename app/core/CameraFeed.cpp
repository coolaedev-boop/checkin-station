#include "CameraFeed.h"
#include "CameraView.h"
#include "CodeReader.h"
#include "Config.h"
#include "Platform.h"
#include "Scanner.h"
#include <mutex>

namespace {
std::mutex g_mutex;
uint16_t*  g_buf[3] = {};
int        g_w = 0, g_h = 0, g_rotation = 0;
int        g_latest = -1, g_inUse = -1;     // buffer indices
uint32_t   g_seq = 0;
// Decoder hand-off: one luminance picture at a time
uint8_t*   g_luma = nullptr;
size_t     g_lumaCap = 0;
int        g_lumaW = 0, g_lumaH = 0;
bool       g_lumaWaiting = false;
// The shutter
CameraFeed::ScanState g_state = CameraFeed::ScanState::Idle;
uint32_t              g_stateSeq = 0, g_scanUntil = 0;
std::string           g_found;
bool                  g_running = false;

void setState(CameraFeed::ScanState s) {   // with g_mutex held
  g_state = s;
  ++g_stateSeq;
}
}  // namespace

bool CameraFeed::start(int w, int h, int rotationCW) {
  stop();
  std::lock_guard<std::mutex> lock(g_mutex);
  g_w = w;
  g_h = h;
  g_rotation = rotationCW;
  for (uint16_t*& b : g_buf) {
    b = static_cast<uint16_t*>(Platform::allocLarge(size_t(w) * h * 2));
    if (!b) return false;
    for (int i = 0; i < w * h; ++i) b[i] = 0;
  }
  g_latest = g_inUse = -1;
  g_lumaWaiting = false;
  g_state = ScanState::Idle;
  g_running = true;
  return true;
}

void CameraFeed::stop() {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_running = false;
  for (uint16_t*& b : g_buf) {
    Platform::freeLarge(b);
    b = nullptr;
  }
  Platform::freeLarge(g_luma);
  g_luma = nullptr;
  g_lumaCap = 0;
  g_latest = g_inUse = -1;
  g_lumaWaiting = false;
}

void CameraFeed::setRotation(int rotationCW) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_rotation = rotationCW;
}

void CameraFeed::onFrame(const uint16_t* frame, int w, int h, int stride) {
  int target = -1, rotation;
  bool wantLuma;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_running) return;
    for (int i = 0; i < 3 && target < 0; ++i)
      if (i != g_latest && i != g_inUse) target = i;
    rotation = g_rotation;
    wantLuma = g_state == ScanState::Looking && !g_lumaWaiting;
    if (wantLuma && g_lumaCap < size_t(w) * h) {
      Platform::freeLarge(g_luma);
      g_luma = static_cast<uint8_t*>(Platform::allocLarge(size_t(w) * h));
      g_lumaCap = g_luma ? size_t(w) * h : 0;
      wantLuma = g_luma != nullptr;
    }
  }
  // The heavy work outside the lock: only this thread writes `target` and the luma buffer
  CameraView::preview(frame, w, h, stride, rotation, g_buf[target], g_w, g_h);
  if (wantLuma) CameraView::luma(frame, w, h, stride, g_luma);
  std::lock_guard<std::mutex> lock(g_mutex);
  g_latest = target;
  ++g_seq;
  if (wantLuma && g_state == ScanState::Looking) {
    g_lumaW = w;
    g_lumaH = h;
    g_lumaWaiting = true;
  }
}

bool CameraFeed::decodeOnce() {
  int w, h;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_running || g_state != ScanState::Looking) return false;
    if (int32_t(Platform::millis() - g_scanUntil) >= 0) {    // looked long enough: nothing there
      setState(ScanState::Missed);
      g_lumaWaiting = false;
      return true;
    }
    if (!g_lumaWaiting) return false;
    w = g_lumaW;
    h = g_lumaH;
  }
  // The camera thread leaves the luma buffer alone while it's waiting
  const std::vector<std::string> codes = CodeReader::read(g_luma, w, h, w);
  std::lock_guard<std::mutex> lock(g_mutex);
  g_lumaWaiting = false;
  if (!codes.empty() && g_state == ScanState::Looking) {
    g_found = codes[0].substr(0, Scanner::BARCODE_MAX_LEN);
    setState(ScanState::Found);
    BESS_LOG("camera", "read %s", g_found.c_str());
    Scanner::inject(g_found);
  }
  return true;
}

void CameraFeed::scan() {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_running) return;
  g_scanUntil = Platform::millis() + CAMERA_SCAN_WINDOW_MS;
  g_lumaWaiting = false;
  setState(ScanState::Looking);
}

CameraFeed::ScanState CameraFeed::scanState(uint32_t& seq, std::string& code) {
  std::lock_guard<std::mutex> lock(g_mutex);
  seq = g_stateSeq;
  code = g_found;
  return g_state;
}

const uint16_t* CameraFeed::acquire(uint32_t& seq) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_running || g_latest < 0 || g_seq == seq) return nullptr;
  seq = g_seq;
  g_inUse = g_latest;
  return g_buf[g_inUse];
}

void CameraFeed::release() {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_inUse = -1;
}

