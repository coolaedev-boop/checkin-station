[← Back to AVTF B.E.S.T. Root](../README.md)

# ESP32-P4 Firmware (`firmware/`)

ESP-IDF **v5.5.5** firmware for the **Waveshare ESP32-P4-WIFI6-Touch-LCD-5** (Rev D handheld). This folder contains the production **AVTF B.E.S.T. v2026.2** terminal firmware (`bess/`) plus two lightweight hardware bring-up diagnostics (`serial` and `panel`).

## Firmware Targets

| Target | Source | Purpose |
|---|---|---|
| **`bess`** *(Production App)* | [`bess/main/`](bess/main/) + [`../app/`](../app/) | Full AVTF B.E.S.T. v2026.2 equipment terminal: 60 Hz LVGL 9.5 UI, PPA landscape/portrait rotation, ESP-Hosted Wi-Fi 6 + BLE scanner, optional OV5647 ZXing-C++ camera scanner, DRV2605L haptics, I2C IMU auto-rotate, battery estimator, LittleFS offline queue, and Excel/Sheets cloud sync. |
| **`serial`** (`rev_d_diagnostics`) | [`main/`](main/), [`components/revd_ppa/`](components/revd_ppa/) | UART-only silicon check: reports chip revision, physical flash size, initialized PSRAM, internal/external heap stats, and runs a verified PPA fill into internal DMA RAM with a guard row. |
| **`panel`** (`rev_d_panel`) | [`panel/main/`](panel/main/), [`../shared/display_test.cpp`](../shared/display_test.cpp), [`../storage/read_probe.cpp`](../storage/read_probe.cpp) | Brings up HX8394 MIPI-DSI + GT911 touch with 90° rotation (`1280 × 720`), renders the shared diagnostic screen, and runs a read-only microSD probe (`/sdcard/probe.bin`). |

---

## Prerequisites & First-Time Setup

1. **ESP-IDF v5.5.5** checked out at `firmware/build/esp-idf` (or set `REVD_IDF=/path/to/esp-idf`).
2. **Local secrets header** for `bess`:
   ```sh
   cp app/config/secrets.example.h app/config/secrets.local.h
   ```
   Fill in Wi-Fi credentials, Settings PIN, and your Microsoft or Google backend settings. (`secrets.local.h` is git-ignored.)
3. **Identify your ESP32-P4 silicon revision** (`rev3_x` or `rev1_3`) using `esptool chip_id` or the `serial` app's `silicon=` log line.

> [!WARNING]
> Always match the build profile (`rev3_x` or `rev1_3`) to your board's actual ESP32-P4 silicon revision. Separate build directories and `sdkconfig` files are maintained automatically by `build.sh`.

---

## Build & Flash

Run from `firmware/` (or prefix with `./firmware/` from the repo root):

```sh
# Production B.E.S.T. firmware
./build.sh bess rev3_x                                      # or rev1_3
./build.sh bess rev3_x -p /dev/cu.usbmodemXXXX flash monitor

# Bring-up diagnostics
./build.sh serial rev3_x -p /dev/cu.usbmodemXXXX flash monitor
./build.sh panel  rev3_x -p /dev/cu.usbmodemXXXX flash monitor
```

> [!NOTE]
> - `build.sh` stores the toolchain and component registry cache in `~/.cache/rev-d-idf-tools` and `~/.cache/rev-d-registry-cache` by default (overridable via `IDF_TOOLS_PATH` and `IDF_COMPONENT_CACHE_PATH`).
> - On first build against a fresh ESP-IDF v5.5.5 checkout, `build.sh` automatically applies [`patches/esp-idf-v5.5.5-ppa-hang.patch`](patches/esp-idf-v5.5.5-ppa-hang.patch) to prevent PPA hangs during rotated partial flushes.
> - Run builds from a normal terminal shell; sandboxed shells block `psutil` / `sysctl()` calls inside ESP-IDF's component manager.

---

## Flash Partition Table (`bess/partitions.csv`)

The production `bess` build targets the board's **32 MB NOR flash** with dual OTA app slots and a 13 MB LittleFS data partition:

| Partition | Type / SubType | Offset | Size | Use |
|---|---|---|---:|---|
| `nvs` | `data` / `nvs` | `0x9000` | 24 KB | Saved Wi-Fi/BLE, orientation, Low Power Mode, haptics calibration |
| `otadata` | `data` / `ota` | `0xF000` | 8 KB | Active OTA slot selector |
| `phy_init` | `data` / `phy` | `0x11000` | 4 KB | RF calibration data |
| `ota_0` | `app` / `ota_0` | `0x20000` | 9 MB | Primary firmware slot |
| `ota_1` | `app` / `ota_1` | auto | 9 MB | Secondary OTA rollback slot |
| `storage` | `data` / `littlefs` | auto | 13 MB | Offline queue (`/data/pending.jsonl`), `/data/battery.bin`, cached item photos |

---

## Core Architecture & Key Patches

- **Dual-Core Split:** LVGL 9.5 runs on **Core 1** at 60 Hz with PPA rotation. Wi-Fi 6, BLE (NimBLE over ESP-Hosted SDIO to the ESP32-C6), OV5647 camera capture + ZXing-C++ decoding, and HTTPS cloud sync run on **Core 0**, passing thread-safe snapshots/queues to the UI.
- **Runtime Rotation Patch:** [`bess/components/esp_lvgl_adapter/PATCHED.md`](bess/components/esp_lvgl_adapter/PATCHED.md) documents the patch enabling runtime 0°/90°/180°/270° rotation through the PPA.
- **Bootloader Size:** `sdkconfig.defaults` sets the bootloader log level to `Warn` (matching Waveshare's examples) so the P4 bootloader stays under the `0x6000` byte limit before partition offset `0x8000`.
- **Non-Destructive SD Probe:** `panel/sdkconfig.defaults` keeps `BSP_SD_FORMAT_ON_MOUNT_FAIL` disabled so failed FAT mounts never format a card.

<details>
<summary><strong>Bring-up image size baseline (2026-11-25, rev3.x)</strong></summary>

| Image | Size | Free in smallest app partition |
|---|---|---|
| Bootloader | `0x5310` | 13% |
| `rev_d_diagnostics.bin` (`serial`) | `0x350B0` (212 KiB) | 79% |
| `rev_d_panel.bin` (`panel`) | `0xCE1B0` (824 KiB) | 45% |

</details>
