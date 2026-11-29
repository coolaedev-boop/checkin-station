# Rev D display diagnostic on macOS

The simulator renders a 1280 × 720 landscape LVGL display with three RGB reference patches and a live touch-coordinate readout. AppKit presents the framebuffer in a resizable window. Mouse presses and drags feed an LVGL pointer device. The screen lives in [shared/display_test.cpp](../shared/display_test.cpp) and is also used by the Waveshare panel diagnostic.

## Build and run

From the repository root on a Mac with Xcode Command Line Tools, fetch the pinned release once and build:

```sh
mkdir -p rev-d/simulator/build
git clone --depth 1 --branch v9.5.0 https://github.com/lvgl/lvgl.git rev-d/simulator/build/lvgl
make -C rev-d/simulator -j8 test
rev-d/simulator/build/rev-d-sim
```

For an existing checkout of this exact version, pass `LVGL_DIR=/absolute/path/to/lvgl` to make. This host baseline uses LVGL v9.5.0 at commit `85aa60d18b3d5e5588d7b247abf90198f07c8a63`. AppKit and ImageIO ship with the macOS SDK. [Upstream release](https://github.com/lvgl/lvgl/releases/tag/v9.5.0)

Click each corner, resize the window and check the coordinate readout. Press **S** to save the current 1280 × 720 framebuffer as a PNG. The test command runs without opening a window, samples the red, green and blue rendered pixels, presses and releases the four corner coordinates and center through LVGL, verifies each press count and coordinate, checks a drag without a second press, and saves `build/diagnostic.png`. Running the command on Apple silicon passed the color and touch checks and produced a 1280 × 720 RGB PNG. Window presentation, mouse mapping and the save dialog require an interactive Mac session for manual acceptance.

## Next integration

The host drives LVGL from the main run loop. The embedded adapter should provide the panel flush, clock and touch callbacks and call the shared screen from its LVGL owner task. The desktop uses a full 32-bit framebuffer so screenshots preserve RGB values. Its CPU timings, memory traffic and draw backend cannot establish P4 frame rates or validate PPA or DMA.

After the panel is running, share asset identifiers and the visual component tree, feed timestamped battery, charging, radio, scanner and OTA events from deterministic host fixtures, and use the same UI message queue on both platforms. Add scanner injection and audio fixtures when their interfaces exist. Store screenshot baselines per logical size and pinned font/asset revision. Measure flush, rendering and input latency separately on physical hardware.
