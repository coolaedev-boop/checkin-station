# ZXing-C++ 3.1.1 (Apache-2.0), vendored in rev-d/third_party/zxing-cpp. Readers only, 1D and
# QR only: the source list and include/Version.h are what ZXing's own CMake picks for
#   -DZXING_READERS=ON -DZXING_WRITERS=OFF -DZXING_ENABLE_1D=ON -DZXING_ENABLE_QRCODE=ON (others OFF)
# (its CMake can't be used directly: its install/export rules trip over IDF's targets).
set(ZX ${CMAKE_CURRENT_LIST_DIR}/../../../../third_party/zxing-cpp/core/src)
set(ZX_SRCS
    Barcode.cpp BarcodeFormat.cpp BinaryBitmap.cpp BitArray.cpp BitMatrix.cpp BitMatrixIO.cpp BitSource.cpp
    CharacterSet.cpp ConcentricFinder.cpp Content.cpp CreateBarcode.cpp ECI.cpp Error.cpp GTIN.cpp
    GlobalHistogramBinarizer.cpp GridSampler.cpp HRI.cpp HybridBinarizer.cpp JSON.cpp LocalGrid.cpp
    MultiFormatReader.cpp PerspectiveTransform.cpp ReadBarcode.cpp ReedSolomon.cpp ResultPoint.cpp
    TextDecoder.cpp Utf.cpp WhiteRectDetector.cpp WriteBarcode.cpp ZXingCpp.cpp libzueci/zueci.c
    oned/ODCodabarReader.cpp oned/ODCode128Reader.cpp oned/ODCode39Reader.cpp oned/ODCode93Reader.cpp
    oned/ODDXFilmEdgeReader.cpp oned/ODDataBarCommon.cpp oned/ODDataBarExpandedBitDecoder.cpp
    oned/ODDataBarExpandedReader.cpp oned/ODDataBarLimitedReader.cpp oned/ODDataBarReader.cpp oned/ODITFReader.cpp
    oned/ODMultiUPCEANReader.cpp oned/ODReader.cpp oned/ODTelepenReader.cpp oned/ODUPCEANCommon.cpp
    qrcode/QRBitMatrixParser.cpp qrcode/QRCodecMode.cpp qrcode/QRDataBlock.cpp qrcode/QRDecoder.cpp
    qrcode/QRDetector.cpp qrcode/QRErrorCorrectionLevel.cpp qrcode/QRFormatInformation.cpp qrcode/QRReader.cpp
    qrcode/QRVersion.cpp)
list(TRANSFORM ZX_SRCS PREPEND ${ZX}/)
idf_component_register(SRCS ${ZX_SRCS} INCLUDE_DIRS ${ZX} include)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -DZXING_INTERNAL -Wno-error -w)
set_source_files_properties(${ZX}/libzueci/zueci.c PROPERTIES COMPILE_FLAGS -DZUECI_EMBED_NO_TO_ECI)
