[← Back to AVTF B.E.S.T. Root](../README.md)

# macOS Desktop Simulator (`simulator/`)

Run the **AVTF B.E.S.T. v2026.2** interface, automated C++ unit tests, and display/touch diagnostics natively on macOS using AppKit + LVGL **v9.5.0** — no ESP32-P4 hardware required.

| Simulator | Location | What It Runs |
|---|---|---|
| **Full B.E.S.T. App Simulator** | [`simulator/bess/`](bess/) | Compiles the exact same [`app/core/`](../app/core/) and [`app/ui/`](../app/ui/) sources as the ESP32-P4 firmware, with mocked BLE scanner, camera barcode fixture, battery/charging states, screenshot generator, and headless unit tests. |
| **Display & Touch Diagnostic** | [`simulator/`](.) | Renders the `1280 × 720` RGB reference patches and touch-coordinate readout shared with `firmware/panel` ([`shared/display_test.cpp`](../shared/display_test.cpp)). |

---

## One-Time Setup

From the repository root on macOS (requires Xcode Command Line Tools and `cmake`):

```sh
mkdir -p simulator/build
git clone --depth 1 --branch v9.5.0 https://github.com/lvgl/lvgl.git simulator/build/lvgl
```

> [!TIP]
> If you already have LVGL `v9.5.0` checked out elsewhere, pass `LVGL_DIR=/absolute/path/to/lvgl` to `make`.

---

## Running the Full B.E.S.T. App (`simulator/bess`)

```sh
# 1. Run headless unit tests (battery estimator, rotation logic, ZXing-C++ camera decoder)
make -C simulator/bess test

# 2. Build and launch the interactive desktop window
make -C simulator/bess -j8
simulator/bess/build/bess-sim

# 3. Export PNG screenshots of every screen (landscape + portrait)
make -C simulator/bess shots
```

### Interactive Controls

- **`Tab`** — Cycle screen orientations (Auto, Landscape, Portrait, and both 180° flipped orientations).
- **Type a barcode + `Return`** — Inject a simulated barcode scan directly into the `Scanner` queue.
- **Camera button** — Opens the live camera scan view aimed at a built-in fixture barcode.
- **Screenshots** — `make -C simulator/bess shots` writes captures to `simulator/bess/build/shots/` and `simulator/bess/build/shots_portrait/`.

---

## Running the Display & Touch Diagnostic (`simulator/`)

```sh
make -C simulator -j8 test
simulator/build/rev-d-sim
```

- Click corners and drag across the window to verify logical touch coordinates.
- Press **`S`** to save the `1280 × 720` framebuffer as a PNG.
- `make -C simulator test` runs headlessly without opening a window, verifies rendered RGB patches plus four corners, center, and drag input, and writes `simulator/build/diagnostic.png`.

> [!NOTE]
> The macOS simulator uses a 32-bit host framebuffer and CPU rendering. Use it to catch UI regressions, verify layouts, and test core C++ logic quickly; always measure actual 60 Hz frame times, PPA acceleration, and power consumption on physical ESP32-P4 hardware.
