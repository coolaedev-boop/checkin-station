#pragma once
// ============================================================================
//  CameraFeed: what happens to camera frames, shared by the firmware and the
//  simulator (they only supply frames and the two threads).
//
//    camera thread   onFrame(): renders the preview into a free buffer (three of them,
//                    so the screen never sees one half-written) and, while a scan is on,
//                    hands the decoder the picture as luminance.
//    UI              acquire()/release() the newest preview; scan() is the shutter: look
//                    for a code for up to CAMERA_SCAN_WINDOW_MS.
//    decoder thread  decodeOnce(): reads codes (CodeReader) during a scan; the first one
//                    goes to the same queue as the Bluetooth scanner (so a camera scan works
//                    exactly like a scanner scan) and ends the scan. Nothing is decoded
//                    between scans: one press, one item, no power spent in between.
// ============================================================================
#include <stdint.h>
#include <string>

namespace CameraFeed {
bool            start(int previewW, int previewH, int rotationCW);   // allocates; false if out of memory
void            stop();                                              // frees (after the threads stopped)
void            setRotation(int rotationCW);
void            onFrame(const uint16_t* frame, int w, int h, int stride);
bool            decodeOnce();                                        // false: nothing waiting
const uint16_t* acquire(uint32_t& seq);    // newest preview if newer than seq (then updates seq), else nullptr
void            release();                 // done drawing the acquired preview
enum class ScanState : uint8_t { Idle, Looking, Found, Missed };
void            scan();                                 // the shutter
ScanState       scanState(uint32_t& seq, std::string& code);   // seq changes with each new state
}  // namespace CameraFeed
