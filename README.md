# AVTF B.E.S.T. — Portable Barcode Equipment Terminal

[![Release](https://img.shields.io/github/v/tag/coolaedev-boop/checkin-station?label=release&sort=semver)](https://github.com/coolaedev-boop/checkin-station/releases)
[![CI](https://github.com/coolaedev-boop/checkin-station/actions/workflows/ci.yml/badge.svg)](https://github.com/coolaedev-boop/checkin-station/actions/workflows/ci.yml)
[![Platform](https://img.shields.io/badge/hardware-ESP32--P4%20(Rev%20D)-E7352C)](docs/hardware.md)
[![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v5.5.5-007ACC)](firmware/README.md)
[![LVGL](https://img.shields.io/badge/UI-LVGL%209.5%20%C2%B7%2060%20fps-2EA44F)](app/README.md)
[![Backends](https://img.shields.io/badge/cloud-Excel%20%7C%20Google%20Sheets-217346)](power-platform/README.md)
[![ReadTheDocs](https://img.shields.io/badge/docs-ReadTheDocs%20(Coming%20Soon)-D97706)](#upcoming-readthedocs-portal)
[![Legacy S3](https://img.shields.io/badge/legacy-ESP32--S3%20archived-6E7681)](https://github.com/coolaedev-boop/checkin-station/tree/legacy/esp32-s3)

**AVTF B.E.S.T. (Barcode Equipment Station Tracker)** is an open-source, battery-powered handheld touchscreen terminal built on the **ESP32-P4** for checking shared equipment in and out. Designed for school AV/film labs, makerspaces, and studios, it replaces spreadsheets-on-a-laptop with a fast 60 fps touch interface, wireless and camera barcode scanning, offline queueing, and a 3D-printed enclosure — backed directly by **Microsoft Excel** or **Google Sheets**.

[What It Does](#what-it-does) · [Visual Showcase](#visual-showcase) · [Architecture](#system-architecture) · [API Structure](#api-structure) · [Quick Start](#quick-start) · [Hardware & 3D Case](#hardware-overview) · [ReadTheDocs](#upcoming-readthedocs-portal) · [Repository Map](#repository-map)

> [!NOTE]
> **Looking for the older ESP32-S3 hardware?** The retired 480 × 320 ESP32-S3 Arduino/PlatformIO station is archived on branch [`legacy/esp32-s3`](https://github.com/coolaedev-boop/checkin-station/tree/legacy/esp32-s3) (annotated tag `s3-final`). Active development lives here on `main` (`v2026.2`, ESP32-P4 Rev D).

---

## What It Does

Pick up the handheld, select your class, name, and project, and scan items in or out — no dedicated server, no monthly subscription, and no desktop OS overhead.

| Capability | How AVTF B.E.S.T. Works |
|---|---|
| **Dual Barcode Scanning** | Pair a Bluetooth LE handheld scanner (HID or serial) **or** tap the built-in rear **OV5647 camera** powered by ZXing-C++ (reads EAN-13/8, UPC-A/E, Code 128/39/93, ITF, Codabar, DataBar, and QR codes at any angle). |
| **60 fps Touch UI & Auto-Rotate** | Runs LVGL 9.5 on a 5-inch 1280 × 720 IPS display with ESP32-P4 hardware PPA rotation, baked Figma art, optional I2C IMU auto-rotation (landscape & portrait), and Apple-style DRV2605L X-axis haptics. |
| **Offline-Safe Cloud Sync** | Logs check-ins, check-outs, new projects, and device telemetry to **Microsoft Excel + Power Automate** or **Google Sheets + Apps Script**. Unsent scans persist in flash (`/data/pending.jsonl`) across Wi-Fi drops and reboots. |
| **Smart Battery & Low Power Mode** | Tracks cell voltage, charge state, wear cycles, and learned runtime without an external fuel gauge. Auto-enables Low Power Mode at 20% (dimmed screen, 30 fps, Wi-Fi modem sleep, slower background sync) and shuts down cleanly at 0%. |
| **Zero-Hardware Mac Simulator** | The exact same `app/core/` and `app/ui/` C++ sources compile natively on macOS with AppKit, so beginners and contributors can run, test, rotate, and screenshot every screen without owning a board. |
| **Open 3D-Printed Enclosure** | Parametric FreeCAD two-tone case (camera and no-camera variants), drop-protective TPU 95A bumper with grips and USB-C dust plug, and pre-sliced Bambu A1 `.3mf` print bundles. |

---

## Visual Showcase

### User Interface (Real B.E.S.T. Screens)

Built from [design/AVTF BESS OS.fig](design/AVTF%20BESS%20OS.fig) and rendered natively on both landscape (`1280 × 720`) and portrait (`720 × 1280`) layouts:

| Sign In | Check In | Live Camera Scan | Check Out Cart | Settings & Telemetry |
| :---: | :---: | :---: | :---: | :---: |
| ![Sign In screen](design/portrait-reference/02_signin.png) | ![Check In screen](design/portrait-reference/04_checkin.png) | ![Camera scan screen](design/portrait-reference/04b_camera.png) | ![Check Out cart screen](design/portrait-reference/05_checkout.png) | ![Settings screen](design/portrait-reference/07_settings.png) |

### Rev D Hardware & 3D-Printed Enclosure

| Exploded Assembly | Assembled with TPU Bumper |
| :---: | :---: |
| ![Exploded Rev D enclosure](cad/out/render_exploded.png) | ![Front view with bumper](cad/out/render_front.png) |

> [!TIP]
> Browse all 19 portrait UI reference captures in [`design/portrait-reference/`](design/portrait-reference/) and the interactive mechanical assembly guide in [`cad/guide/index.html`](cad/guide/index.html).

---

## System Architecture

The codebase separates **hardware-independent application logic** (`app/`) from **platform adapters** (`firmware/bess/` and `simulator/bess/`). On the ESP32-P4, Core 1 renders LVGL at 60 Hz while Core 0 handles Wi-Fi 6, BLE, camera capture, and cloud sync over thread-safe queues.

```mermaid
flowchart LR
  subgraph HW["Hardware (Waveshare ESP32-P4 Rev D)"]
    P4["ESP32-P4 Dual-Core 400MHz + 5-inch DSI"]
    C6["ESP32-C6 Radio (Wi-Fi 6 + BLE)"]
    CAM["OV5647 MIPI-CSI Camera (Optional)"]
    ADD["DRV2605L Haptics + IMU + 3000mAh LiPo"]
  end

  subgraph APP["Shared C++ Application (app/)"]
    UI["app/ui/ (13 LVGL 9.5 Screens)"]
    CORE["app/core/ (Session, Inventory, Battery, Camera, Rotation)"]
    SVC["app/services/ (Cloud, Network, Scanner, Camera, Device, Photos)"]
    UI --> CORE
    CORE --> SVC
  end

  subgraph TARGETS["Swappable Runtime Targets"]
    FW["firmware/bess/ (ESP-IDF 5.5.5, PPA, 2x9MB OTA, 13MB LittleFS)"]
    SIM["simulator/bess/ (macOS AppKit Window + Headless C++ Tests)"]
  end

  subgraph CLOUD["Selectable Cloud Backends"]
    MS["Microsoft: Power Automate + Excel Office Script + Web Dashboard"]
    GG["Google Fallback: Apps Script Web App + Sheets + Drive"]
  end

  HW --> FW
  SVC --> FW
  SVC --> SIM
  FW -->|HTTPS JSON| MS
  FW -.->|HTTPS JSON fallback| GG
```

### 32 MB Onboard Flash Layout (`firmware/bess/partitions.csv`)

| Partition | Type | Size | Purpose |
|---|---|---:|---|
| `nvs` / `otadata` / `phy_init` | System data | 36 KB | Wi-Fi/BLE preferences, orientation, OTA boot metadata |
| `ota_0` | App slot A | 9 MB | Active firmware image |
| `ota_1` | App slot B | 9 MB | Inactive slot reserved for safe dual-slot OTA rollback |
| `storage` | LittleFS | 13 MB | Offline scan queue (`/data/pending.jsonl`), battery stats, cached item photos |

---

## API Structure

Both cloud backends implement the **same logical JSON contract** so the handheld firmware switches between Microsoft and Google purely through `app/config/secrets.local.h`.

### Device-to-Cloud Request Flow

```mermaid
sequenceDiagram
  autonumber
  participant Dev as ESP32-P4 Terminal
  participant Ingress as Cloud Ingress (Power Automate / Apps Script)
  participant Guard as Single-Writer Lock (ExecutorGuard / LockService)
  participant Sheet as Workbook (Excel / Google Sheets)

  Dev->>Ingress: POST snapshot (token, device)
  Ingress->>Guard: Acquire exclusive write/read slot
  Guard->>Sheet: Read Items, Roster, Projects + dataVer
  Sheet-->>Dev: JSON snapshot + ImageHash list

  Dev->>Ingress: POST event (action, barcode, person, project, requestId)
  Ingress->>Guard: Deduplicate by requestId
  Guard->>Sheet: Update Item status + append Log row
  Sheet-->>Dev: ok: true + updated dataVer

  opt Item photo hash changed
    Dev->>Ingress: POST image (barcode)
    Ingress-->>Dev: Base64 JPEG (up to 48 KB)
  end

  Dev->>Ingress: POST metrics (battery, heap, PSRAM, RSSI, add-ons)
  Ingress-->>Dev: ok: true + current dataVer
```

### Station & Dashboard API Endpoints

| Operation (`type`) | Direction | Purpose | Microsoft (`power-platform/`) | Google (`apps-script/`) |
|---|---|---|---|---|
| `snapshot` | Device ← Cloud | Pulls active `Items`, `Roster`, `Projects`, `dataVer`, and photo hashes. | `POST {type: "snapshot", token, device}` | `GET ?action=snapshot&token=...` |
| `event` | Device → Cloud | Logs `checkin` or `checkout` with `barcode`, `class`, `person`, `project`, and idempotent `requestId`. | `POST {type: "event", action, barcode, ...}` | `POST {type: "event", ...}` |
| `project` | Device → Cloud | Creates a new project entered on the Sign-In screen. | `POST {type: "project", name, class, by}` | `POST {type: "project", ...}` |
| `metrics` | Device → Cloud | Uploads battery health, heap/PSRAM, chip temp, Wi-Fi RSSI, reset reason, and detected add-ons. | `POST {type: "metrics", ...}` (every 5 min) | `POST {type: "metrics", ...}` (every 1 min) |
| `image` | Device ← Cloud | Downloads one item photo (JPEG ≤ 48 KB, base64) when its `ImageHash` changes. | `POST {type: "image", barcode}` | `GET ?action=image&barcode=...` |
| `dashboard` / `admin` | Web ↔ Cloud | Powers the live web dashboard and role-gated editor CRUD (`viewer` vs `editor` access codes). | Power Automate Web API → Shared Executor | `GET`/`POST` with `DASHBOARD_TOKEN` / `ADMIN_TOKEN` |

### Workbook / Spreadsheet Data Model

Both backends maintain the same human-readable tables:

| Sheet / Table | Contents |
|---|---|
| `Items` | Equipment inventory (`Barcode`, `Name`, `Status`, `Holder`, `Description`, `ImageHash`, `Active`, `Modified`, `ID`) |
| `Roster` | Student/member list grouped by `Class` |
| `Projects` | Active projects optionally scoped to a `Class` |
| `Log` & `ArchiveLog` | Timestamped check-in/check-out history and new-year archived logs |
| `Metrics` | Rolling station telemetry (battery, memory, RSSI, uptime, add-ons) |
| `Categories` & `Changes` | Barcode prefix labels (e.g., `CAM`) and dashboard edit audit trail |

<details>
<summary><strong>Sample JSON payloads &amp; internal C++ service interfaces</strong></summary>

#### Example Check-Out Event Payload (`power-platform/power-automate/request.schema.json`)

```json
{
  "type": "event",
  "token": "<YOUR_32_CHAR_DEVICE_TOKEN>",
  "device": "<YOUR_STATION_ID>",
  "requestId": "evt-20261209-000142",
  "action": "checkout",
  "barcode": "036000291452",
  "class": "2A",
  "person": "Ava Thompson",
  "project": "Film Club"
}
```

#### Internal C++ Service Layer (`app/services/`)

Every hardware dependency sits behind a small C++ namespace so `firmware/bess/` and `simulator/bess/` can swap implementations cleanly:

| Header | Responsibility |
|---|---|
| [`app/services/Cloud.h`](app/services/Cloud.h) | Non-blocking background sync queue (`sendEvent`, `createProject`, `requestSync`, `status`, `backendName`) |
| [`app/services/Network.h`](app/services/Network.h) | Wi-Fi scan, connect, reconnect, and credential persistence on the ESP32-C6 |
| [`app/services/Scanner.h`](app/services/Scanner.h) | BLE HID/serial scanner discovery, pairing, barcode queue, and `inject()` hook shared with the camera |
| [`app/services/Camera.h`](app/services/Camera.h) | Optional OV5647 MIPI-CSI stream lifecycle (`begin`, `present`, `open`, `close`) |
| [`app/services/Device.h`](app/services/Device.h) | Chip telemetry, battery ADC/Low Power Mode, DRV2605L haptics, I2C IMU motion, and boot progress |
| [`app/services/Photos.h`](app/services/Photos.h) | Hardware-decoded & rounded JPEG cache for item photo wells |

</details>

---

## Quick Start

Choose the track that matches what you want to do first.

### Path 1 — Try the App on macOS (No Hardware Needed, ~2 Minutes)

Requires macOS with Xcode Command Line Tools (`xcode-select --install`) and `cmake`.

```sh
git clone https://github.com/coolaedev-boop/checkin-station.git
cd checkin-station

# Fetch pinned LVGL v9.5.0 once
mkdir -p simulator/build
git clone --depth 1 --branch v9.5.0 https://github.com/lvgl/lvgl.git simulator/build/lvgl

# Run automated unit tests (battery estimator, rotation logic, ZXing camera decoder)
make -C simulator/bess test

# Build and launch the interactive desktop simulator
make -C simulator/bess -j8
simulator/bess/build/bess-sim
```

> [!TIP]
> Inside the interactive simulator, press **`Tab`** to cycle orientations (landscape, portrait, flipped) and type a barcode followed by **`Return`** to simulate a scanner beep. Run `make -C simulator/bess shots` to export PNG screenshots of every screen.

### Path 2 — Build & Flash the ESP32-P4 Hardware

Requires [ESP-IDF v5.5.5](https://github.com/espressif/esp-idf/releases/tag/v5.5.5) checked out at `firmware/build/esp-idf` (or pointed to via `REVD_IDF`).

1. **Create your local secrets file** (git-ignored):
   ```sh
   cp app/config/secrets.example.h app/config/secrets.local.h
   ```
   Edit `app/config/secrets.local.h` with your Wi-Fi credentials, 6-digit Settings PIN, and either Microsoft (`POWER_AUTOMATE_URL` + `POWER_AUTOMATE_DEVICE_TOKEN`) or Google (`SCRIPT_URL` + `API_TOKEN`).
2. **Build and flash** using the profile matching your ESP32-P4 silicon revision (`rev3_x` or `rev1_3`):
   ```sh
   ./firmware/build.sh bess rev3_x
   ./firmware/build.sh bess rev3_x -p /dev/cu.usbmodemXXXX flash monitor
   ```

> [!WARNING]
> **Match your ESP32-P4 silicon revision (`rev3_x` vs `rev1_3`) before flashing.** Using the wrong PSRAM/silicon profile prevents clean boot. If you are unsure which silicon revision your board has, flash `./firmware/build.sh serial rev3_x flash monitor` first or check `esptool chip_id`. See [`firmware/README.md`](firmware/README.md) for details.

### Path 3 — Set Up a Cloud Backend (Excel or Google Sheets)

| Backend | Best For | Setup Guide | Local Verification |
|---|---|---|---|
| **Microsoft Excel + Power Automate** (`power-platform/`) | Schools and organizations on Microsoft 365 without Google accounts. Includes a standalone web dashboard served via Power Automate flows. | [`power-platform/SETUP.md`](power-platform/SETUP.md) & [`WEB-HOSTING.md`](power-platform/WEB-HOSTING.md) | `node power-platform/tools/build.mjs && node --test power-platform/tests/*.test.mjs` |
| **Google Sheets + Apps Script** (`apps-script/`) | Fast personal or Google Workspace deployments (sub-second responses vs Excel's 15–35 s script calls). | [`apps-script/README.md`](apps-script/README.md) | Deploy `apps-script/station/Code.gs` and run `setup()` once |

> [!IMPORTANT]
> Never commit `app/config/secrets.local.h`, Power Automate access codes, or live Google Apps Script tokens. See [`SECURITY.md`](SECURITY.md) before deploying.

### Path 4 — 3D Print & Assemble the Rev D Enclosure

Ready-to-print Bambu Studio `.3mf` projects (case + POWER button on plate 1, TPU 95A bumper + tethered USB-C dust plug on plate 2) live in [`cad/print/`](cad/print/):

- With rear camera: `cad/print/Camera/PETG/RevD_Camera_PETG_Full_A1.3mf` (or `PLA`)
- Without rear camera: `cad/print/NoCamera/PETG/RevD_NoCamera_PETG_Full_A1.3mf` (or `PLA`)

See [`cad/README.md`](cad/README.md) for the complete bill of materials, DRV2605L haptics wiring, and step-by-step assembly instructions.

---

## Hardware Overview

| Subsystem | Rev D Component | Notes |
|---|---|---|
| **Main Board** | Waveshare `ESP32-P4-WIFI6-Touch-LCD-5` | Dual-core RISC-V @ 400 MHz, 32 MB PSRAM, 32 MB NOR Flash, Hardware PPA & JPEG decoder |
| **Display & Touch** | 5-inch IPS, `720 × 1280` (HX8394 MIPI-DSI + GT911) | Driven at 60 Hz with PPA rotation into `1280 × 720` landscape or portrait |
| **Wireless Radio** | Onboard `ESP32-C6-MINI-1` over SDIO | Wi-Fi 6 + Bluetooth Low Energy (ESP-Hosted) |
| **Barcode Scanning** | BLE Scanner (e.g., NETUM NT-1228BC) + Optional OV5647 CSI Camera | Both inputs feed the exact same `Scanner` event queue |
| **Battery & Power** | 3.7 V 3000 mAh LiPo (`103665`, JST 1.25) + ETA6098 charger | See [`docs/hardware.md`](docs/hardware.md#power-plugging-in-usb-c-restarts-the-board) for the optional 1000 µF hold-up capacitor fix |
| **Haptics & Motion** | Optional Adafruit DRV2605L + X-axis LRA + I2C IMU (`0x68`–`0x6B`) | Auto-detected on I2C (`GPIO7`/`GPIO8`) at boot |
| **Audio** | ES8311 codec + 8 Ω 2 W speaker | Included with the Waveshare board |
| **Dimensions** | `74.8 × 131.0 × 22.8 mm` (`80.1 × 136.3 × 26.1 mm` with TPU bumper) | Two-tone PLA/PETG shell + black TPU 95A bumper |

---

## Upcoming ReadTheDocs Portal

> [!IMPORTANT]
> **Dedicated ReadTheDocs documentation is coming soon!** The repository is already scaffolded with [`.readthedocs.yaml`](.readthedocs.yaml) and [`mkdocs.yml`](mkdocs.yml) (MkDocs Material) so versioned guides for `v2026.2` and `s3-final` can publish automatically as soon as the ReadTheDocs project is connected.

```mermaid
flowchart LR
  RTD["ReadTheDocs Portal (Coming Soon)"]
  RTD --> GS["Getting Started (2-Min Mac Sim, First Flash, Secrets)"]
  RTD --> HW["Hardware & Enclosure (BOM, Wiring, Hold-Up Cap, 3D Print)"]
  RTD --> FW["Firmware & UI (Dual-Core LVGL, Figma Pipeline, Auto-Rotate, Power)"]
  RTD --> API["Cloud & API Reference (JSON Schema, Excel Setup, Apps Script, Cache)"]
  RTD --> DEV["Testing & Contributing (Unit Tests, Storage Probe, License Notices)"]
```

| Planned ReadTheDocs Section | Current In-Repo Source |
|---|---|
| Getting Started & Quick Start | [`README.md`](README.md), [`docs/index.md`](docs/index.md), [`simulator/README.md`](simulator/README.md) |
| Hardware, Power & BOM | [`docs/hardware.md`](docs/hardware.md), [`cad/README.md`](cad/README.md) |
| Firmware & Application Architecture | [`app/README.md`](app/README.md), [`firmware/README.md`](firmware/README.md), [`docs/architecture.md`](docs/architecture.md) |
| Cloud Backends & API Reference | [`power-platform/README.md`](power-platform/README.md), [`power-platform/SETUP.md`](power-platform/SETUP.md), [`apps-script/README.md`](apps-script/README.md) |
| Dependencies & Compatibility | [`docs/dependencies.md`](docs/dependencies.md), [`compliance/THIRD_PARTY_LICENSES.txt`](compliance/THIRD_PARTY_LICENSES.txt) |

---

## Repository Map

| Folder | What Lives Here | Guide |
|---|---|---|
| [`app/`](app/) | Shared C++ application (`core/`, `ui/`, `services/`, `config/`, baked `assets/generated/`) | [`app/README.md`](app/README.md) |
| [`firmware/`](firmware/) | ESP-IDF 5.5.5 projects (`bess` production app, `serial` & `panel` diagnostics, `build.sh`, PPA patch) | [`firmware/README.md`](firmware/README.md) |
| [`simulator/`](simulator/) | macOS AppKit simulators (`bess/` full app + unit tests, root display/touch diagnostic) | [`simulator/README.md`](simulator/README.md) |
| [`power-platform/`](power-platform/) | Microsoft Excel Office Script, Power Automate flow blueprints, web dashboard, and 34 Node tests | [`power-platform/README.md`](power-platform/README.md) |
| [`apps-script/`](apps-script/) | Google Apps Script station backend (`Code.gs`) and shared `Dashboard.html` UI source | [`apps-script/README.md`](apps-script/README.md) |
| [`cad/`](cad/) | Parametric FreeCAD Rev D enclosure macro, STEP/STL exports, renders, assembly guide, and Bambu A1 `.3mf` files | [`cad/README.md`](cad/README.md) |
| [`design/`](design/) | Source Figma archive (`AVTF BESS OS.fig`), dithered background, and 19 portrait UI reference captures | [`app/README.md`](app/README.md#changing-the-design) |
| [`tools/`](tools/) | Figma-to-LVGL asset compiler (`tools/figma/`) and third-party license notice generator (`tools/licenses/`) | [`tools/figma/build.sh`](tools/figma/build.sh) |
| [`storage/`](storage/) | Portable read-only file length & IEEE CRC-32 probe for verifying microSD cards | [`storage/README.md`](storage/README.md) |
| [`docs/`](docs/) | Hardware compatibility record, architecture, dependency matrix, and ReadTheDocs entry point | [`docs/index.md`](docs/index.md) |
| [`compliance/`](compliance/) | Generated third-party open-source software license notices | [`compliance/THIRD_PARTY_LICENSES.txt`](compliance/THIRD_PARTY_LICENSES.txt) |

---

## Hardware Generations & Roadmap

### Branch & Release History

| Branch / Tag | Hardware Platform | Status |
|---|---|---|
| `main` / `v2026.2` | Waveshare ESP32-P4 5" (`1280 × 720`, ESP-IDF 5.5.5 + LVGL 9.5) | **Active** |
| `legacy/esp32-s3` / `s3-final` | ESP32-S3 + 4" SPI (`480 × 320`, Arduino/PlatformIO) | Archived |

### Project Roadmap

- [x] Core ESP32-P4 application (`app/core` + 13 Figma-matched LVGL 9.5 screens)
- [x] Landscape & portrait auto-rotation via hardware PPA + optional I2C IMU
- [x] Dual barcode scanning (BLE HID/serial scanners + OV5647 camera with ZXing-C++)
- [x] Flash-backed offline queue, battery estimator, and Low Power Mode
- [x] Dual cloud backends (Microsoft Excel/Power Automate + Google Apps Script) with 34 automated backend tests
- [x] Parametric FreeCAD enclosure, TPU bumper, and Bambu A1 `.3mf` print profiles
- [x] GitHub Actions CI & ReadTheDocs (`MkDocs Material`) repository scaffold
- [ ] Publish live ReadTheDocs site (`v2026.2` & `s3-final` versioned docs)
- [ ] Over-the-air (OTA) firmware rollout pipeline using the reserved dual 9 MB app slots
- [ ] Linux / SDL desktop simulator backend alongside macOS AppKit

---

## Contributing, Security & Notices

- **Contributing:** Start with [`CONTRIBUTING.md`](CONTRIBUTING.md) for local test commands and PR guidelines.
- **Security:** See [`SECURITY.md`](SECURITY.md) for credential hygiene and vulnerability reporting.
- **Third-Party Open-Source Notices:** Full license texts for ESP-IDF components, LVGL, ZXing-C++, NimBLE, Lexend fonts, and Tabler icons are maintained in [`compliance/THIRD_PARTY_LICENSES.txt`](compliance/THIRD_PARTY_LICENSES.txt) (generated via `tools/licenses/make_notices.py`).
