#pragma once
// ============================================================================
//  Photos: item photos for the image well on Check In / Check Out.
//
//  Cloud downloads each item's JPEG to <dataDir>/items/<barcode>.jpg when its hash in
//  the Sheet changes. At boot the loading screen decodes them all (up to a memory
//  budget) into ready-to-draw images sized and corner-rounded for the well, so showing
//  one is a plain blit: no JPEG decode, scaling or masking while someone is scanning.
// ============================================================================
#include <stdint.h>
#include <string>
#include "lvgl.h"

namespace Photos {
constexpr int32_t W = 351, H = 322, RADIUS = 15;   // inside the well's 1 px border (Figma ImageDisplay 353x324 r16)

// Boot: decode every stored photo. Calls progress(done, total) as it goes. Any thread.
void preload(void (*progress)(uint32_t done, uint32_t total));

// The photo for this barcode, or nullptr. UI thread only. Decodes on demand if it wasn't
// preloaded (over budget, or downloaded since boot).
const lv_image_dsc_t* get(const std::string& barcode);

// Cloud calls these from its task after writing or deleting a file.
void changed(const std::string& barcode);
uint32_t revision();          // bumps when any photo changes (the UI re-fetches what it shows)

std::string filePath(const std::string& barcode);   // <dataDir>/items/<barcode>.jpg

// Platform part: decode a JPEG file to RGB565 (any size). Returns false if it can't.
// The caller frees *pixels with Platform::freeLarge.
bool decodeJpeg(const std::string& path, uint16_t** pixels, int32_t* w, int32_t* h);
}  // namespace Photos
