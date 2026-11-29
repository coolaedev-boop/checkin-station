# AVTF B.E.S.S. v2026.2

The equipment check-in/out app for the Rev D handheld (Waveshare ESP32-P4-WIFI6-Touch-LCD-5, 1280 × 720), rebuilt from the Figma file in [`design/AVTF BESS OS.fig`](../design/AVTF%20BESS%20OS.fig). It does the same job as the ESP32-S3 station in the repository root and talks to the same Google Apps Script backend (`apps-script/station/Code.gs`).

| Folder | What's in it |
|---|---|
| `core/` | Session, inventory, photo cache, boot sequence. Plain C++, no LVGL except photo descriptors |
| `ui/` | Every screen, the theme and the chrome, all at Figma coordinates |
| `services/` | Interfaces the core and UI use: Cloud, Network, Scanner, Device (telemetry, battery, haptics), Photos, Platform |
| `config/` | `Config.h` (timings, battery divider). Secrets go in `secrets.local.h`, which git ignores. Copy `secrets.example.h` to start one |
| `assets/generated/` | Baked images and Lexend fonts made by `tools/figma/build.sh`. Don't edit them by hand |

The firmware (`firmware/bess`) and the Mac simulator (`simulator/bess`) each implement `services/` and compile the same `core/` and `ui/`.

## Screens

Loading → Sign In → Check In ⇄ Check Out, plus Settings: PIN, then Overview, Bluetooth and Wi-Fi.

- **Loading.** The waves drift sideways, which is the only animation, as asked. Item photos are decoded while the progress bar fills ("12/23 Images Loaded").
- **Sign In.** Class chips come from the roster. Name and project are dropdowns; projects can belong to one class. Create Project opens the keyboard, adds the project at once and queues it for the Sheet.
- **Check In.** Every scan is a return. The screen shows the item's name, barcode, description and photo. Check In returns everything scanned.
- **Check Out.** The cart. Tap a row to see its photo, Remove takes it out, and Check Out borrows the lot.
- **Settings.** Asks for the PIN every time. Overview has the scanner, Wi-Fi and Sheets status, Force Sync and telemetry. The Bluetooth and Wi-Fi pages work as on the S3.

Screens switch instantly with no transitions. A scan before anyone signs in waits until someone does. Three minutes idle signs out, and one minute idle dims the backlight.

### One edge rule

Outlined controls get a `Theme::BORDER` (5 px) black outline. Filled red buttons have no outline. Cards and display boxes keep a 1 px soft line. The baked tab strip uses the same width, set by `BORDER` in `tools/figma/make_assets.py`. Change both together.

## Why it's fast

- **Baked art.** Gradients, the bottom wave, card bodies with their big soft shadows, the logo and the gear are flattened into one opaque RGB565 background per layout, with Bayer dithering so the pinks don't band. Shadows are the most expensive thing LVGL draws; here they cost a plain copy.
- **Light widgets.** Every object starts from `lv_obj_remove_style_all()` and shares a few static styles. There's no default theme and no press or focus transitions. Disabled buttons use solid washed-out colours instead of opacity, so nothing needs a translucent layer.
- **Redraw only what changes.** Labels and visibility only change when the value does. Status icons restyle only when a link goes up or down. Lists relabel in place and are rebuilt only when their rows change.
- **The wave.** It's one pre-generated strip, one and a bit periods wide, moved sideways. Each frame copies an opaque image over about 1280 × 336 pixels; nothing is rasterised.
- **Photos.** Each JPEG is decoded once, by the P4's hardware decoder, into an image already sized and corner-rounded for the well. Showing one is a blit, with no decode, scaling or masking during a scan.
- **Threads.** LVGL runs on core 1 at a 60 Hz refresh, with the PPA doing the 90° rotation. Wi-Fi, Bluetooth and Apps Script tasks run on core 0 and talk to the UI through queues and mutex-guarded snapshots. Anything that reaches the C6 radio, such as Wi-Fi signal strength, is read by the Wi-Fi task, never by the UI.
- **Build.** The firmware is built with `-O2` and runs at 400 MHz. Large buffers go to PSRAM; the internal RAM stays free for DMA and the stacks.

## Text placement

`Theme::text()` takes a Figma text box's top-left corner. Figma puts the baseline one em below that point, while LVGL puts it at the font's tallest glyph. `text()` corrects for this, so labels land within 1 px of the design. That was measured against renders of the Figma frames.

## Changing the design

1. Edit the Figma file and save a copy over `design/AVTF BESS OS.fig`.
2. Run `npm install` once in `tools/figma`, then `tools/figma/build.sh`.
3. Check the result in the simulator: `make -C simulator/bess shots` writes every screen to `simulator/bess/build/shots/`.

Positions of the live widgets are written in the screen files, beside the Figma layer names. A moved button means a small code change there.
