# Portable smart barcode terminal · Rev D

This directory contains the ESP32-P4 terminal project. **The app is AVTF B.E.S.T. (Barcode Equipment Station Tracker) v2026.2:** see [app/README.md](app/README.md) for the screens, the design pipeline and how it stays fast; it builds with `firmware/build.sh bess <rev3_x|rev1_3>` and runs on a Mac with `make -C simulator/bess`. The repository root contains the earlier ESP32-S3 check-in station. Start with the [hardware report](docs/hardware.md) for the exact Waveshare model and the outstanding scanner, power and enclosure questions.

| Engineering deliverable | Location |
|---|---|
| Hardware compatibility, confirmed and unconfirmed specifications | [Model-specific hardware report](docs/hardware.md#documented-specifications-and-outstanding-checks) |
| Subsystem architecture and graphics memory budget | [Architecture](docs/architecture.md#responsibilities) |
| Dependencies, software versions and compatibility | [Version matrix](docs/dependencies.md) |
| Hardware bring-up plan and acceptance evidence | [Bench sequence](docs/architecture.md#bring-up-sequence-and-exit-evidence) |
| Incremental implementation roadmap | [Milestones](docs/architecture.md#incremental-roadmap) |
| Desktop simulator architecture | [Host and device boundaries](docs/architecture.md#desktop-simulator-evolution) and [Mac build instructions](simulator/README.md) |
| Risk register | [Risks and validation gates](docs/hardware.md#risk-register-and-physical-validation-gates) |
| Missing component measurements | [Measurement sheet](docs/hardware.md#measurement-sheet-for-mechanical-design) |
| Decisions requiring owner input | [Hardware and design decisions](docs/hardware.md#inputs-and-decisions) |
| Original requirements | [Supplied project brief](docs/project-brief.md) |
| Enclosure CAD (FreeCAD, parametric) | [Slim screen enclosure](cad/README.md): macro, Params sheet, STEP/STL, parts list |

## First diagnostics

- **Mac display and touch.** The LVGL 9.5.0 diagnostic runs at 1280 × 720. Numbered corners and primary-color patches expose orientation and channel-order problems, and the touch readout shows logical coordinates. The Mac build uses AppKit for windowing and input. The headless test checks three rendered colors and all four corners plus center. [Simulator guide](simulator/README.md)
- **P4 silicon and memory.** The serial application reports silicon revision, flash capacity, initialized PSRAM and internal/external heap statistics. An offscreen PPA smoke test fills 64 × 31 RGB565 pixels in internal DMA memory, checks every pixel and verifies the adjacent guard row. Its elapsed time measures one blocking call. Frame rate and continuous-load performance require a panel workload. [Firmware guide](firmware/README.md)
- **Physical panel and card.** A separate BSP diagnostic uses the shared LVGL view, requests landscape rotation and probes a known file after SD mounting. The small host command computes the same byte count and CRC on the source fixture. Compare both outputs before measuring throughput. [Read probe](storage/README.md)

## First bench session

Bring the camera-free board SKU and PCB markings, USB-UART boot output and the intact scanner model label. Match the silicon revision to the firmware profile before flashing. A USB-powered panel session can proceed independently of the scanner transplant, cell selection and external power switch. Supply the Rev D CAD archive and intended 1280 × 720 Figma source when available so measured fit and visual comparison can begin.
