#include "CodeReader.h"
#include "ReadBarcode.h"

std::vector<std::string> CodeReader::read(const uint8_t* luma, int width, int height, int stride) {
  std::vector<std::string> out;
  try {   // ZXing reports some malformed input with exceptions: a bad frame is just no code
    ZXing::ImageView image(luma, width, height, ZXing::ImageFormat::Lum, stride);
    ZXing::ReaderOptions options;
    options.setFormats(ZXing::BarcodeFormat::AllLinear | ZXing::BarcodeFormat::QRCode | ZXing::BarcodeFormat::MicroQRCode);
    options.setTryHarder(false);          // a live camera gets another chance 100 ms later
    options.setTryRotate(true);           // held sideways, or the screen turned
    options.setTryInvert(false);
    options.setTryDownscale(true);        // big QR codes close up
    options.setMaxNumberOfSymbols(4);
    for (const ZXing::Barcode& b : ZXing::ReadBarcodes(image, options)) {
      if (!b.isValid() || b.text().empty()) continue;
      std::string text = b.text();
      // A UPC-A is an EAN-13 starting with 0, and ZXing reports it that way. Scanners (and the
      // Sheet) use the 12-digit UPC-A form: match them.
      if (b.format() == ZXing::BarcodeFormat::EAN13 && text.size() == 13 && text[0] == '0') text.erase(0, 1);
      out.push_back(text);
    }
  } catch (...) {
  }
  return out;
}
