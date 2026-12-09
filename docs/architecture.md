# Rev D subsystem architecture and implementation roadmap

## Repository boundary

The root PlatformIO build drives an ESP32-S3, an SPI ST7796S display, and the existing equipment check-in application. It has its own BLE, inventory, Google Sheets and telemetry contracts. Rev D has a separate ESP-IDF entry point. Its only initial user interface is for engineering diagnostics. Reuse the existing station's experience with LVGL, host tests and screenshots where portable. Bringing across the inventory schema or cloud integration would require a product decision.

The local Design/Design.fig archive contains a Figma canvas, thumbnail, image and metadata. Its sibling check-in screen export is 480 × 320. The supplied brief describes a new landscape target of 1280 × 720. No Rev D CAD package or identified Rev D screen set was found during inspection. Keep device-specific styling and enclosure tolerances open until those inputs arrive.

## Responsibilities

| Boundary | Device implementation | Desktop implementation and contract |
|---|---|---|
| Display, pointer and clock | Waveshare DSI and GT911 setup from the matching BSP example. One owner maps rotation and input coordinates | 1280 × 720 LVGL surface, mouse or scripted pointer, monotonic time. Replay identical logical touches on each target |
| UI and diagnostics | One owner calls LVGL and consumes bounded status updates. Essential fonts, fallback icons and error text available from flash | Compile the same widget and navigation sources. Inject typed status updates. Display the source of each reading |
| Graphics and assets | Start with a static frame and a small dirty region. Compare supported PPA operations with a CPU reference. Allocate DMA-compatible buffers according to the driver contract | Use software rendering as a pixel reference. Read the same asset manifest from a local directory. Capture fixed-time screenshots for comparison |
| Storage and settings | SDMMC/FatFS for removable assets, NVS for small settings. Load asynchronously and report missing media or decode errors to UI | Use fixture directories including absent, corrupt and oversized assets. The portable read probe compares fixture length and CRC |
| Radio and scanner | Hosted networking through the C6. Choose a scanner transport after protocol capture. Queue complete scan events with explicit overflow handling | Script disconnect, reconnect, repeated input and manual scan injection. Preserve distinct input events until product rules define duplicate handling |
| Power and audio | Publish voltage, state of charge, charge state and sample validity independently. Queue short audio clips. Make startup usable if either service fails | Script charge transitions and stale readings. Route clips to a host sink, with deterministic silent mode for tests |
| Update and recovery | HTTPS, signed images, inactive slot, target compatibility check and boot self-test before confirmation. Size slots using the linked binary; keep assets and user data outside them | Model cancellation, transfer failure, pending validation and rollback as separate states, then verify reset and bootloader behavior on silicon |

Use one storage worker for blocking file operations. Post small completion records to the UI. Keep decoded buffers owned until display transfer completion. Coalesce replaceable telemetry, count dropped events and keep commands separate from samples. Add workers for radio or audio when integration requires them. Record peak queue depth and stack high-water marks during concurrency tests.

## Display and memory budget

At 1280 × 720, a tightly packed RGB565 frame takes 1,843,200 bytes. Two take 3,686,400 bytes. A full-screen 32-bit intermediate adds another 3,686,400 bytes before alignment, descriptors and decoder workspace. Record free internal DMA-capable memory, largest eligible allocation and free PSRAM before display start, after first paint and under load. Allocation success depends on capability and contiguity as well as total bytes.

For rotation, display a different label and color in each corner. Verify corner, center and drag coordinates against the displayed targets. Choose the physical top edge first. Apply each rotation once across panel, LVGL and input driver. At a 60 Hz design target the frame interval is about 16.7 ms. Measure completed presentations separately from time spent submitting work or refreshing the same buffer.

## Bring-up sequence and exit evidence

| Gate | Action | Evidence needed to advance |
|---|---|---|
| 0. Identify the unit | Photograph board and connectors, record SKU and PCB marking, identify silicon revision via boot output or read-only chip query. Use USB-UART for the baseline | Board ledger includes flash ID/size, silicon revision, factory firmware identity, matching schematic and selected build profile |
| 1. Prove the toolchain | Build the matching vendor example and our serial diagnostic separately. Save SDK version, dependency lock, sdkconfig and build log | Repeated cold boots give coherent chip, flash and heap readings. Compare configured, detected and allocatable capacity separately |
| 2. Display and touch | Run the vendor panel/touch demo unchanged, then draw landscape color bars and five labeled touch targets through the shared UI | Photograph the screen, log target and measured coordinates, exercise drag across both axes, reset and retest |
| 3. Memory and acceleration | Record display buffer placement, sizes and stride. Run equivalent fill, blend, scale and rotation workloads with supported PPA and software paths | Matching reference output at edges and alpha boundaries. Report submit and completion times, memory deltas, missed frames and any fallback |
| 4. Removable storage | Boot with no card, then test the owned 128 MB card. Inspect its filesystem, use a mount with auto-format disabled, read a known file and compare bytes and CRC with the host | Essential UI available in both cases. Verify read-failure recovery and remount on a disposable fixture. Measure cold and repeated reads independently |
| 5. Peripherals | Test a short audio clip, Wi-Fi discovery/reconnect, then BLE discovery independently with matching C6 firmware. Test the intact scanner before considering a transplant | Record actual protocol, payload framing, scan mode, reconnect behavior and audio underruns. Repeat while the display redraws |
| 6. Portable operation | With verified cell, polarity and charge limits, measure rail current and temperatures for boot, charging, rendering, audio, RF and sleep | Record peak load, runtime under a defined duty cycle, off-state draw and whether charging works while off. Review latch circuit only after power-path verification |
| 7. Recovery | Exercise failed asset loads, full queues, loss of radio, interrupted downloads and failed post-update boot on a recoverable test unit | UI remains responsive, prior slot is recoverable, data and assets survive. No irreversible security provisioning in this bring-up |

For each run retain board/PCB and silicon revision, firmware revision, build profile, supply, card and panel configuration, test steps, raw log and observed result. Keep factory recovery access available throughout prototyping.

## Incremental roadmap

1. **Foundation.** Serial hardware diagnostics, host-rendered diagnostic UI and read-only storage fixture. Verify the baseline independently on host and target.
2. **Shared display milestone.** Run the same LVGL screen on the physical board, drive it with touch and replay the same taps on desktop. Compare captured frames and log memory deltas.
3. **Rendering and asset experiments.** Measure static UI, scroll, fresh SVG rasterization, cached SVG, translucent cards, fades, scale, rotation, transitions, cached shadows, low-resolution blur and image decode. Repeat alongside audio, scans and Wi-Fi. Record distributions and worst frame, cache hit/miss, failures and largest available block. Select formats, cache size and visual effects from the results.
4. **Design implementation.** Import the approved Rev D Figma assets, tokens, component states and motion timings. Implement reusable widgets, navigation and interruptible transitions. Review screenshot pairs at the same state and explain any rendering substitutions.
5. **Scanner integration.** Implement the transport demonstrated by the intact scanner, including framing, reconnect and backpressure. Keep scan contents out of ordinary logs. Introduce business behavior only after the workflow is specified.
6. **Power and OTA.** Add verified battery telemetry, brightness and sleep controls. Exercise charging, low-battery update policy, image authenticity, interrupted update and rollback before enabling field updates.
7. **Mechanical integration and qualification.** Update the supplied CAD from measured datums, print PETG, validate fit, scanner optics, RF, lanyard load, thermal behavior and servicing. Authorize the PA12 revision after physical testing.

## Desktop simulator evolution

Start with the host diagnostic view and fixed-size display. Share LVGL widget sources and renderer-independent state across host and device. Keep platform adapters at the two entry points. Next add pointer replay, fixed clock and screenshot fixtures for navigation. Add battery, charging, Wi-Fi, BLE, scanner and OTA state injection as those services acquire real contracts. Feed mock scans through the same bounded event queue as hardware. Exercise sound and asset errors with deterministic fixtures. Host timing is useful for finding regressions between host builds. Establish the device frame budget, flash throughput and power budget on the board.
