#pragma once
// EAN-13 / UPC-A drawing for the simulator's camera and the camera test: a real barcode
// in a synthetic camera picture, so the actual reader (ZXing) runs on it.
#include <stdint.h>
#include <string>

namespace Ean13 {
// 95 modules: 1 = bar. code: 13 digits (UPC-A: "0" + its 12). Returns "" if not digits.
inline std::string modules(const std::string& code) {
  static const char* L[] = {"0001101", "0011001", "0010011", "0111101", "0100011",
                            "0110001", "0101111", "0111011", "0110111", "0001011"};
  static const char* G[] = {"0100111", "0110011", "0011011", "0100001", "0011101",
                            "0111001", "0000101", "0010001", "0001001", "0010111"};
  static const char* PARITY[] = {"LLLLLL", "LLGLGG", "LLGGLG", "LLGGGL", "LGLLGG",
                                 "LGGLLG", "LGGGLL", "LGLGLG", "LGLGGL", "LGGLGL"};
  if (code.size() != 13) return "";
  for (char c : code)
    if (c < '0' || c > '9') return "";
  std::string m = "101";
  for (int i = 1; i <= 6; ++i) m += (PARITY[code[0] - '0'][i - 1] == 'L' ? L : G)[code[i] - '0'];
  m += "01010";
  for (int i = 7; i <= 12; ++i) {
    std::string r = L[code[i] - '0'];
    for (char& c : r) c = c == '0' ? '1' : '0';
    m += r;
  }
  return m + "101";
}

// An upright w x h RGB565 picture: grey-ish paper with noise, a white label, the barcode
// centred with `module` px bars. Like a camera looking at a box.
inline void draw(uint16_t* px, int w, int h, const std::string& code13, int module, uint32_t seed) {
  auto rgb = [](int v) { v = v < 0 ? 0 : v > 255 ? 255 : v; return uint16_t(((v >> 3) << 11) | ((v >> 2) << 5) | (v >> 3)); };
  for (int i = 0; i < w * h; ++i) {
    seed = seed * 1664525u + 1013904223u;
    px[i] = rgb(150 + int(seed >> 28) - 8);
  }
  const std::string m = modules(code13);
  const int bw = int(m.size()) * module, bh = h / 3, x0 = (w - bw) / 2, y0 = (h - bh) / 2;
  for (int y = y0 - 30; y < y0 + bh + 30; ++y)
    for (int x = x0 - 12 * module; x < x0 + bw + 12 * module; ++x)
      if (x >= 0 && y >= 0 && x < w && y < h) px[y * w + x] = rgb(235);
  for (int y = y0; y < y0 + bh; ++y)
    for (size_t k = 0; k < m.size(); ++k)
      if (m[k] == '1')
        for (int x = x0 + int(k) * module; x < x0 + int(k + 1) * module; ++x) px[y * w + x] = rgb(25);
}
}  // namespace Ean13
