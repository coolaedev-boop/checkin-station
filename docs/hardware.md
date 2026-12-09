# Rev D hardware compatibility and bench record

**Engineering disposition, 2026-11-25.** Waveshare's camera-free ESP32-P4-WIFI6-Touch-LCD-5, SKU **33762**, provides the display, memory, audio and interfaces required for a USB-powered prototype. SKU 33763 adds a camera. The scanner's BLE profile, the external latch, cell compatibility and compact fit still control whether the complete terminal is feasible. Verification below applies to manufacturer documentation. No purchased unit, power trace or Rev D CAD assembly was available to validate the assembled device. [Waveshare product documentation](https://docs.waveshare.com/ESP32-P4-WIFI6-Touch-LCD-5)

## Documented specifications and outstanding checks

| Subsystem | Documented for the selected model | Acceptance evidence still needed |
| --- | --- | --- |
| Processor and memory | Dual high-performance cores and a low-power core. 32 MB in-package PSRAM and GD25Q256 32 MB NOR. [Board hardware audit](https://github.com/waveshareteam/ESP32-P4-WIFI6-Touch-LCD-5/blob/main/docs/HARDWARE.md) | Record ordering SKU, PCB markings, actual chip revision, detected flash, PSRAM size and configured clocks. Select the matching silicon profile. |
| Panel and touch | 5-inch IPS, 720 × 1280 native portrait, two DSI lanes, HX8394 panel controller and GT911 capacitive touch. The BSP controls reset and backlight. Touch reset and interrupt GPIO mappings have outstanding evidence limits. [Waveshare board support](https://github.com/waveshareteam/ESP32-P4-WIFI6-Touch-LCD-5) | Run vendor examples 07 and 08. Show labelled corners and a center cross in 1280 × 720 landscape, then log coordinates at each point and along edges. Verify brightness, color order and orientation after reboot. |
| Graphics | The P4 has PPA and a JPEG codec. PPA supports scale/rotate/mirror, blending and fill. [Espressif PPA guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32p4/api-reference/peripherals/ppa.html) | An RGB565 frame is 1,843,200 bytes. Two consume 3,686,400 bytes before layers, rotation buffers and assets. Verify eligible buffer alignment, largest free DMA block, PSRAM placement, transfer completion and tearing. Measure refresh separately from UI frame delivery. |
| microSD | Board has a four-data-line SD/MMC connection and a TF socket. [Board hardware audit](https://github.com/waveshareteam/ESP32-P4-WIFI6-Touch-LCD-5/blob/main/docs/HARDWARE.md) | Inventory and back up existing 128 MB media. Try a read-only mount, list and checksum a known file. Run create/sync/remount/readback on a spare card. Confirm capacity and boot without media. |
| Radio | ESP32-C6-MINI-1 on SDIO supplies 2.4 GHz Wi-Fi 6 and Bluetooth LE. Vendor example 04 exercises Wi-Fi. [Board repository](https://github.com/waveshareteam/ESP32-P4-WIFI6-Touch-LCD-5) | Record both firmwares. Demonstrate BLE central discovery, bonding if required and decoded input while Wi-Fi transfers data. A successful Wi-Fi connection alone gives no scanner-profile evidence. |
| USB and audio | USB-to-UART Type-C supports supply, programming and debug. Separate high-speed USB OTG port. ES8311 playback codec, amplifier, ES7210 input, dual microphones. Vendor recommends an 8 Ω, 2 W speaker on the locking GH1.25 header. [Board interfaces](https://docs.waveshare.com/ESP32-P4-WIFI6-Touch-LCD-5) | Check included speaker and plug. Play a short tone while measuring supply peaks. For USB scanner fallback, verify OTG cable role, VBUS supply/budget, enumeration and recovery-port access in enclosure. |
| Main power | 3.7 V two-pin MX1.25 battery header. Published schematic shows U19 ETA6098 charger, U20 ECJ23001-4FCBD6 key controller, and BAT_ADC divider connected to GPIO20. Vendor describes short press for on and a two-second press for off. [Product schematic](https://github.com/waveshareteam/ESP32-P4-WIFI6-Touch-LCD-5/blob/main/hardware/schematic/ESP32-P4-WIFI6-Touch-LCD-5-Schematic.pdf) · [Button and connector descriptions](https://docs.waveshare.com/ESP32-P4-WIFI6-Touch-LCD-5) | Match schematic revision to PCB. Establish charger configuration, charge limits, connector polarity and battery rating before mating. Calibrate voltage against a meter under charge and load. Quantify required charge-percentage accuracy before deciding on MAX17048. |

## Scanner transport and fit

NETUM specifies a **linear CCD, red LED illumination and 1D decoding** for NT-1228BC. The external scanner measures 170 × 75 × 90 mm and weighs approximately 186 g. Its supported connection families include Bluetooth, a 2.4 GHz dongle and a USB cable. The setup guidance lists separate Bluetooth keyboard, SPP and BLE modes, and USB HID/CDC options. A keyboard profile identified only as “Bluetooth HID” leaves the LE transport ambiguous. [NETUM model specifications](https://support.netum.net/hc/en-us/articles/43479146308891-NT-1228BC-Barcode-Scanner-Complete-Specifications) · [NETUM setup manual](https://support.netum.net/hc/en-us/articles/49408930454555-Wireless-Barcode-Scanner-Setup-Manual)

1. Test the intact scanner on its own power. Record model label, firmware, selected mode, keyboard layout and terminator. Read known Code 128 and EAN samples on a reference host. Record trigger and auto-scan behavior.
2. Inspect BLE services with the scanner in its documented BLE mode. Look for HID service 0x1812 and input reports, or identify the vendor's notification service using its developer documentation and a known test label. Test link loss, reconnect, repeated labels and split reports against a known scan sequence. Distinguish a Classic-only HID/SPP result from an LE service.
3. If the C6 hosted path cannot deliver the sequence, test a direct USB cable in HID mode on a reference host, then test the P4 OTG port with verified VBUS. Capture VID/PID, descriptors, key reports, suffix and peak current before selecting the interface.
4. Keep the original optical carrier, window, shielding and trigger intact during transport tests. A **54 × 42 × 25 mm** internal envelope is a proposal from the brief. Transplant feasibility requires permission to inspect internals, measurements and comparison scans through a prototype insert.

## Measurement sheet for mechanical design

Use millimetres. Photograph each datum and record part number, revision, instrument and uncertainty. Reference enclosure coordinates to the front glass plane and two adjacent glass edges. Record the direction of the view so front and rear offsets cannot be mirrored accidentally.

| Item | Starting values | Record before CAD release |
| --- | --- | --- |
| Display stack | Glass 126.90 × 70.70, active area 110.32 × 62.28, PCB 118.50 × 64.50. [Manufacturer dimension drawing](https://docs.waveshare.com/assets/images/ESP32-P4-WIFI6-Touch-LCD-5-details-size-592c28b7d56e8d4d2858da3a529e2642.webp) | X/Y offset of glass to PCB, four hole centers and diameters, glass and total Z, tallest backside parts including header, adhesive, panel cable bend radius, edge clearances and antenna keep-out. |
| USB-C access | Drawing gives 17.95 between port centers. | Per-port X/Y/Z and insertion axis, plug/cable overmold sweep, panel wall and flange thickness, extension depth/strain relief, access to boot/reset and USB-to-UART. |
| Battery | Brief's 60 × 50 × 7.3 is a reference for one pack. | Selected pack and protection PCB maximum L/W/T, allowable swelling allowance from supplier, wire exit and plug dimensions, cable routing and separation from screw tips and heat sources. |
| Scanner | Compact shell target 202 × 88 × 34 and scanner cavity from brief. | Carrier, PCB, original window, battery, switch and flex envelope; hole coordinates, lens to window distance and angle, illuminated field clearance, shielding, strain relief and service extraction path. |
| Switch and speaker | Provisional bore 12.2, head recess 16.2. | Actual panel cutout, shoulder, thread/nut depth, throw in each state, terminal plus wire projection, speaker grille area, driver diameter/depth and wire path. |
| Lanyard and shell | Brief describes two approximately 4 mm openings and a reinforced bridge. | Bridge cross section, edge radii, cord diameter, clearance to cable and board, fastener engagement, assembled mass and center of gravity. Validate load path on PETG prototype and repeat on final PA12 material. |

## Power: plugging in USB-C restarts the board

**Cause (from the schematic, 2026-12-09).** On battery, the 5 V rail (`VCC_5V`) comes from U17, a boost converter on the cell. Plugging in USB switches that boost off through Q5 (BSS138, gate on `VCC'_5V` through R67 1 kΩ). Q5 turns on when USB has risen only to about 1.5 V, long before USB can carry the board. For that gap the rail has only about 1 µF on `VCC_5V`/`Boost_5V` and 10 µF on `Core_5V`. Under the board's roughly 0.4 A load, those drain in microseconds, so the 3.3 V buck (MP1658, U2) drops out and the P4 restarts. The power-key latch U20 runs from the same rail, so it can lose its state too. Unplugging has the same gap the other way: the boost has to soft-start again. The CH343 is not the cause: it runs from `ESP_3V3`, and a wall charger never toggles DTR/RTS.

Firmware can't stop the reset. What it does now (core/Battery.cpp, core/Power.cpp, main.cpp):

- **After a restart it picks up where it left off.** The battery's last state is saved: percent, resting voltage, and whether it was charging or charged. A charger's push on the cell since then (+60 mV) means it comes back already **Charging** at the same percent, with no 2-minute "Measuring".
- **Queued check-ins survive the restart.** The upload queue is on flash (`/data/pending.jsonl`).
- **Plugging in and unplugging are seen within about 4 s.** The screen lights, the device buzzes, and it shows "Charging · 47%" or "On battery · 47%".
- **At 0% it shuts down cleanly** instead of browning out mid-write. It saves, shows the empty battery, then sleeps and checks for a charger every 30 s. A press of POWER won't start it again on an empty cell; a charger will.

**Fix: hold-up capacitor (no board soldering).** Put a 1000 µF, 6.3–10 V, low-ESR capacitor across header **pin 3 (5 V, `VCC_5V`)** and **pin 5 (GND)**, with + on pin 3. It holds the rail up while USB takes over: about 2.5 ms at 0.4 A before the rail falls 1 V.
- Solder it onto the same 2 × 3 header block as the haptics wiring (cad/README.md, Haptics).
- A polymer type (8 × 8 mm or lower) fits best beside the battery bay. Dry-fit it first.
- Parts: [Amazon search: 1000uF 6.3V polymer capacitor](https://www.amazon.com/s?k=1000uF+6.3V+polymer+capacitor) or [low-ESR electrolytic](https://www.amazon.com/s?k=1000uF+10V+low+esr+capacitor).

Check: with the app running on battery, plug in and unplug 10 times. Uptime in Settings must keep counting, and telemetry `resetReason` must not change.

**Fix B (SMD rework, more robust):** add 10 µF from Q5's gate to GND. With R67 this delays the boost switch-off about 5–10 ms, until USB is fully up; the two ideal-diode switches (Q4, Q7) then hand over with no gap. Unplugging still relies on the boost's soft-start, so the header capacitor helps there too.

## Risk register and physical validation gates

| Priority | Failure and consequence | Evidence required to close |
| --- | --- | --- |
| High | Wrong P4 silicon profile prevents boot or reliable PSRAM operation. | Capture ROM probe and boot log. Build the matching vendor profile in its own build directory and repeat power-cycle plus memory stress test. |
| High | Cell/charger mismatch causes overheating or pack cutoff. | Verify pack datasheet including charge voltage/current, discharge peaks, temperature range and protection. Trace plug polarity independently. Measure charge current, peak combined display/radio/audio load and enclosed temperatures against part ratings. |
| High | Latching contact holds the momentary key active, or power drops during writes. | Use onboard button as baseline. Characterize supply and key waveforms for USB present/absent, charging, off, cold start and reset. Evaluate a separate state-sensing/pulse interface that requests a filesystem flush before shutdown. Verify switch position and rails converge after resets/cable changes, off-state charge current, and successful remount. |
| High | Scanner internals, RF antenna or field of view conflict with enclosure. | Baseline decode ranges and link quality with intact housing. Use a removable insert and compare repeatability across distances, angles and ambient light. Verify visual fit, thermal clearance and service access before final manufacture. |
| High | BLE mode differs by firmware or depends on Classic. | Save advertisement, service/report inventory and a successful P4 scan/reconnect trace, or qualify USB fallback with the intended power arrangement. |
| Medium | Rotation/copies consume bandwidth, UI tears or misses target frame times. | Benchmark the same scene on hardware with software and supported PPA paths, record frame-time distribution and free memory while touching and reading SD. |
| Medium | Small card, unexpected ejection, power loss or full volume interrupts UI/OTA. | Verify missing, full and read-only card behavior. Use disposable test media for interruption tests. Keep serial recovery accessible and validate rollback using a test image. |
| Medium | Battery life or surface temperature misses handheld requirements. | Log duty-cycle energy across dim, active, scan, radio and audio states with scanner supply recorded separately. Measure full active runtime to declared cutoff. Treat 4–8 hours as a target. |
| Medium | Cord anchor, button or USB opening fails in service. | Use a weighted dummy, fit representative plugs, cycle insertions and test cord pull with agreed loads. Repeat on final material with production fasteners. |
| High | A new image boots but fails before the panel initializes, leaving the handheld unusable. | Test signed-image validation, target/silicon mismatch, interrupted inactive-slot write and failed first-boot self-test. Confirm rollback and USB recovery before selecting the field partition layout. |
| Medium | Dependency upgrades change BSP initialization, pixel output or wireless host/peer compatibility. | Pin the known build, keep the lockfile, reproduce baseline screenshots and cold boot, and record both radio firmware versions on each upgrade. |
| Medium | SVG decode or transient layers exhaust contiguous memory even with adequate total PSRAM. | Measure largest eligible block before and after repeated transitions, cap the decoded cache, and exercise allocation failure with flash-resident fallback assets. |

## Inputs and decisions

- Supply board SKU, photos of both sides and printed revision, chip probe, scanner label/firmware and existing card details. These select profiles and establish the bench inventory.
- Supply the actual Rev D archive and dimensional records before revising geometry. Choose a switch and a protected pack with dimensional and electrical drawings.
- Decide whether an independent scanner battery and removable scanner insert are acceptable for prototype testing. Evaluate any replacement OEM engine only after transport and fit results.
- Confirm desired operation when USB is inserted with the switch off, whether the external port must support OTG, and the expected user-visible shutdown behavior.
- Set acceptance values for charge estimation error, runtime workload, scanner working range, lanyard load and comfort after the first baseline. Supply product-specific workflows and their Figma source separately.
