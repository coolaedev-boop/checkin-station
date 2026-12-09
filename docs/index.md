# AVTF B.E.S.T. Documentation

Welcome to the documentation for **AVTF B.E.S.T. (Barcode Equipment Station Tracker) v2026.2** — an open-source, ESP32-P4 portable barcode equipment terminal with dual Microsoft Excel and Google Sheets cloud backends.

## Start Here

- **[Architecture & Roadmap](architecture.md)** — Portable C++ boundaries (`app/`, `firmware/bess/`, `simulator/bess/`), display memory budget, bring-up gates, and milestones.
- **[Hardware & Power](hardware.md)** — Waveshare `ESP32-P4-WIFI6-Touch-LCD-5` compatibility record, scanner options, mechanical measurement sheet, and the USB-C plug-in hold-up capacitor fix.
- **[Dependencies & Versions](dependencies.md)** — Pinned ESP-IDF `v5.5.5`, LVGL `v9.5.0`, BSP, ESP-Hosted, and NimBLE compatibility matrix.
- **[Project Brief](project-brief.md)** — Original industrial design, hardware evolution (Rev A through Rev D), and product goals.

## Module Guides (on GitHub)

- [Application UI, Screens & Asset Pipeline](https://github.com/coolaedev-boop/checkin-station/blob/main/app/README.md)
- [ESP32-P4 Firmware Build & Flash Guide](https://github.com/coolaedev-boop/checkin-station/blob/main/firmware/README.md)
- [macOS Simulator & Unit Tests](https://github.com/coolaedev-boop/checkin-station/blob/main/simulator/README.md)
- [Microsoft Power Platform Backend & Web Dashboard](https://github.com/coolaedev-boop/checkin-station/blob/main/power-platform/README.md)
- [Google Apps Script Fallback Backend](https://github.com/coolaedev-boop/checkin-station/blob/main/apps-script/README.md)
- [3D Enclosure CAD, BOM & Bambu A1 Print Profiles](https://github.com/coolaedev-boop/checkin-station/blob/main/cad/README.md)
- [Storage Read-Only CRC Probe](https://github.com/coolaedev-boop/checkin-station/blob/main/storage/README.md)
