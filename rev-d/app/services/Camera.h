#pragma once
// ============================================================================
//  Camera: the board's MIPI-CSI camera (OV5647) as a barcode scanner. Optional:
//  without one (or with USE_CAMERA off) present() is false and the UI hides it.
//  Frames go through CameraFeed (core/): preview for the screen, codes into the
//  scanner queue. Firmware: firmware/bess/main/Camera.cpp; simulator: sim_services.
// ============================================================================

namespace Camera {
void        begin();                    // boot: look for the camera (no streaming yet)
bool        present();
const char* sensor();                   // "OV5647", or "none"
// Stream: preview (w x h, turned rotationCW) plus reading codes, until close(). Camera on
// only while open: it draws about as much as the backlight.
bool        open(int previewW, int previewH, int rotationCW);
void        close();
bool        isOpen();
}  // namespace Camera
