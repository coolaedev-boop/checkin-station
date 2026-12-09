#include "CameraView.h"

void CameraView::preview(const uint16_t* frame, int fw, int fh, int stride, int rot, uint16_t* out, int ow, int oh) {
  // Size of the frame once turned
  const bool swap = rot == 90 || rot == 270;
  const int  tw = swap ? fh : fw, th = swap ? fw : fh;
  // Cover: scale so the turned frame fills the preview, centre crop. 16.16 fixed point.
  const uint32_t sx = uint32_t((uint64_t(tw) << 16) / ow), sy = uint32_t((uint64_t(th) << 16) / oh);
  const uint32_t s = sx < sy ? sx : sy;                         // the smaller step covers both ways
  const int x0 = (tw - int((uint64_t(ow) * s) >> 16)) / 2, y0 = (th - int((uint64_t(oh) * s) >> 16)) / 2;
  for (int y = 0; y < oh; ++y) {
    const int ty = y0 + int((uint64_t(y) * s) >> 16);
    uint16_t* row = out + y * ow;
    for (int x = 0; x < ow; ++x) {
      const int tx = x0 + int((uint64_t(x) * s) >> 16);
      int fx, fy;                                               // turned (tx, ty) -> frame pixel
      switch (rot) {
        case 90:  fx = ty;          fy = fh - 1 - tx; break;
        case 180: fx = fw - 1 - tx; fy = fh - 1 - ty; break;
        case 270: fx = fw - 1 - ty; fy = tx;          break;
        default:  fx = tx;          fy = ty;          break;
      }
      row[x] = frame[fy * stride + fx];
    }
  }
}

void CameraView::luma(const uint16_t* frame, int w, int h, int stride, uint8_t* out) {
  for (int y = 0; y < h; ++y) {
    const uint16_t* in = frame + y * stride;
    uint8_t*        o  = out + y * w;
    for (int x = 0; x < w; ++x) {
      const uint16_t c = in[x];
      // Y = 0.299 R + 0.587 G + 0.114 B with R, B 5 bits and G 6 bits scaled to 8
      const uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
      o[x] = uint8_t((r * 2519 + g * 2433 + b * 960) >> 10);   // .299*255/31*1024 etc.: white = 255
    }
  }
}
