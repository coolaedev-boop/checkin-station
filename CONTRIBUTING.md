# Contributing to AVTF B.E.S.T.

Thanks for your interest in contributing to **AVTF B.E.S.T.** (Barcode Equipment Station Tracker)! Whether you are fixing a typo, testing on hardware, refining the 3D-printed case, or improving the C++ app or cloud backends, this guide will get you started quickly.

## Branch Structure

- **`main`** — Active **ESP32-P4 (Rev D)** terminal (`v2026.2` and onward). Open all new pull requests against `main`.
- **`legacy/esp32-s3`** (tag `s3-final`) — Archived ESP32-S3 Arduino/PlatformIO station kept for historical reference.

## Beginner-Friendly Local Setup

You do **not** need ESP32-P4 hardware to work on UI screens, app logic, or cloud backends:

1. **Test the app on macOS (no hardware required):**
   ```sh
   mkdir -p simulator/build
   git clone --depth 1 --branch v9.5.0 https://github.com/lvgl/lvgl.git simulator/build/lvgl
   make -C simulator/bess test
   make -C simulator/bess -j8 && simulator/bess/build/bess-sim
   ```
2. **Test the Microsoft Power Platform backend (Node.js 22.18+, no npm dependencies):**
   ```sh
   node power-platform/tools/build.mjs
   node --test power-platform/tests/*.test.mjs
   ```
3. **Test the storage read probe:**
   ```sh
   c++ -std=c++17 -O2 -Wall -Wextra storage/read_probe.cpp storage/probe_main.cpp -o /tmp/revd-read-probe
   python3 storage/test_probe.py /tmp/revd-read-probe
   ```

## Submitting Changes

1. Fork the repository and create a feature branch from `main` (for example, `fix/battery-estimate` or `docs/setup-guide`).
2. Keep hardware-independent logic in `app/core/` and `app/ui/`, and keep platform adapters inside `firmware/bess/main/` or `simulator/bess/`.
3. Never commit `app/config/secrets.local.h`, real Wi-Fi credentials, signed Power Automate URLs, or personal API tokens.
4. If you add or upgrade a third-party dependency, regenerate third-party notices with `python3 tools/licenses/make_notices.py` (see `compliance/THIRD_PARTY_LICENSES.txt`).
5. Run the relevant test suites above and open a pull request using the PR template.
