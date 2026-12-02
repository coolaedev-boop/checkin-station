#pragma once
// ============================================================================
//  CameraView: picture plumbing between the camera and the screen, kept out of the
//  drivers so the simulator and the tests run exactly this.
// ============================================================================
#include <stdint.h>

namespace CameraView {
// Fill an outW x outH RGB565 preview from a camera frame (RGB565, frameW x frameH, stride in
// pixels): turned rotationCW degrees (0/90/180/270), scaled to cover the preview with the
// middle kept (like a phone camera), nearest pixel.
void preview(const uint16_t* frame, int frameW, int frameH, int frameStride, int rotationCW, uint16_t* out, int outW,
             int outH);
// RGB565 -> 8-bit luminance (for the decoder), same size.
void luma(const uint16_t* frame, int w, int h, int stride, uint8_t* out);
// How far to turn the camera picture so it's upright: the camera's own turn on the bare
// panel (Config.h CAMERA_ROTATION) and how the UI is drawn on the panel (adapter angle).
inline int uprightRotation(int cameraOnPanel, int panelToScreenAdapterAngle) {
  return (cameraOnPanel + 360 - panelToScreenAdapterAngle) % 360;
}
}  // namespace CameraView
