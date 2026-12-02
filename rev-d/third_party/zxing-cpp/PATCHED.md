# ZXing-C++ 3.1.1 (Apache-2.0, see LICENSE)

`core/` from https://github.com/zxing-cpp/zxing-cpp/releases/tag/v3.1.1, for camera barcode
scanning. Built as the firmware component `firmware/bess/components/zxing` (readers only, 1D
and QR) and by `simulator/bess/Makefile`.

- Removed: `src/aztec`, `src/datamatrix`, `src/maxicode`, `src/pdf417`, `src/libzint` (formats
  and the new writer not used).
- `src/oned/ODDXFilmEdgeReader.cpp`: one cast, marked "Rev D" (on RISC-V `uint32_t` is
  `unsigned long`, which made an `appendBits` call ambiguous).
