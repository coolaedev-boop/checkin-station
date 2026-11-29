# Rev D firmware

Two ESP-IDF 5.5.5 bring-up images for the Waveshare ESP32-P4-WIFI6-Touch-LCD-5. Neither one contains product functionality.

| App | Source | What it reports |
| --- | --- | --- |
| `serial` (`rev_d_diagnostics`) | `main/`, `components/revd_ppa/` | Silicon revision, physical flash size, initialized PSRAM, internal/external heap (free, largest block, low water), then a verified PPA fill into internal DMA memory with a guard row. Output goes to the UART log only, so the panel doesn't need to work. |
| `panel` (`rev_d_panel`) | `panel/main/`, `../shared/display_test.cpp`, `../storage/read_probe.cpp` | Starts the BSP display (HX8394 MIPI-DSI, GT911 touch) with 90° rotation into 1280 × 720 landscape, then shows the same diagnostic screen as the Mac simulator. Mounts the microSD, only reads from it (`/sdcard/probe.bin`), and writes nothing. Logs its byte count and CRC32, then unmounts. |

## Build

Use one profile per silicon revision. Read the revision from the serial app's `silicon=` line, or from `esptool chip_id`, before choosing one. Builds and sdkconfigs for different profiles stay in separate directories.

```sh
./build.sh serial rev3_x        # or rev1_3
./build.sh panel  rev3_x
./build.sh panel  rev3_x -p /dev/cu.usbmodemXXXX flash monitor
```

`build.sh` expects ESP-IDF at `build/esp-idf`, which is a v5.5.5 checkout. The toolchain and component cache default to `/private/tmp/rev-d-idf-tools` and `/private/tmp/rev-d-registry-cache`. **macOS clears `/tmp` on reboot.** To keep them, set `IDF_TOOLS_PATH` and `IDF_COMPONENT_CACHE_PATH` to durable folders and run `build/esp-idf/install.sh esp32p4` once.

The ESP-IDF component manager reads the process table through `psutil`. Sandboxed shells deny that call and the configure step fails with `PermissionError ... sysctl()`. Run builds from a normal terminal.

## Configuration notes

- `sdkconfig.defaults` sets the bootloader log level to Warn, the same as Waveshare's examples. At the default Info level the P4 bootloader is 0x60C0 bytes, which exceeds the 0x6000 limit at partition offset 0x8000.
- `panel/sdkconfig.defaults` keeps `BSP_SD_FORMAT_ON_MOUNT_FAIL` off. If FAT mounting fails, the probe logs the error and leaves the card untouched.
- Both images use the single-app partition table. The dual-slot OTA layout waits until binary growth has been measured.

## Size baseline (2026-11-25, rev3.x)

| Image | Size | Free in smallest app partition |
| --- | --- | --- |
| Bootloader | 0x5310 | 13 % |
| `rev_d_diagnostics.bin` | 0x350B0 (212 KiB) | 79 % |
| `rev_d_panel.bin` | 0xCE1B0 (824 KiB) | 45 % |

The only compiler warning is `-Wmissing-field-initializers`, raised inside the vendor macro `ESP_LV_ADAPTER_DEFAULT_CONFIG()`.
