#pragma once
// ============================================================================
//  CodeReader: finds barcodes in a camera picture (ZXing-C++, third_party/zxing-cpp).
//  1D: EAN-13/8, UPC-A/E, Code 128/39/93, ITF, Codabar, DataBar. 2D: QR (and Micro QR).
//  Any angle. Plain C++: the firmware's camera task and the simulator both use it.
// ============================================================================
#include <stdint.h>
#include <string>
#include <vector>

namespace CodeReader {
// 8-bit luminance, `stride` bytes per row. Returns the text of every code found. UPC-A comes
// back as its 12 digits, as a barcode scanner sends it.
std::vector<std::string> read(const uint8_t* luma, int width, int height, int stride);
}
