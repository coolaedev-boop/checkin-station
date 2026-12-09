[← Back to AVTF B.E.S.T. Root](../README.md)

# AVTF B.E.S.T. v2026.2

**B.E.S.T. = Barcode Equipment Station Tracker.** (It was called B.E.S.S., Barcode Equipment Scanner System, until December 2026. The `bess` folder names, the `AVTF BESS OS.fig` file name and the `AVTF BESS OS` mentions in the asset pipeline are the old name and were left alone so builds and paths keep working.)

The equipment check-in/out app for the Rev D handheld (Waveshare ESP32-P4-WIFI6-Touch-LCD-5, 1280 × 720), rebuilt from the Figma file in [`design/AVTF BESS OS.fig`](../design/AVTF%20BESS%20OS.fig). It supersedes the retired ESP32-S3 station (archived on branch `legacy/esp32-s3`, tag `s3-final`) and talks to the same backends (see [Backend](#backend)).

| Folder | What's in it |
|---|---|
| `core/` | Session, inventory, photo cache, boot sequence, battery estimator and Low Power Mode. Plain C++, no LVGL except photo descriptors |
| `ui/` | Every screen, the theme and the chrome, all at Figma coordinates |
| `services/` | Interfaces the core and UI use: Cloud, Network, Scanner, Device (telemetry, battery, haptics), Photos, Platform |
| `config/` | `Config.h` (timings, battery divider). Secrets go in `secrets.local.h`, which git ignores. Copy `secrets.example.h` to start one |
| `assets/generated/` | Baked images and Lexend fonts made by `tools/figma/build.sh`. Don't edit them by hand |

The firmware (`firmware/bess`) and the Mac simulator (`simulator/bess`) each implement `services/` and compile the same `core/` and `ui/`.

## Backend

The station talks to one of two backends, picked in the git-ignored `config/secrets.local.h`:

- **Microsoft** (`power-platform/`), when `POWER_AUTOMATE_URL` and `POWER_AUTOMATE_DEVICE_TOKEN` are set. It talks to the *Station Device* Power Automate flow, which runs the Office Script in the Excel workbook. Every request is a JSON POST with the token and the station's 12-character hex device ID (`snapshot`, `event`, `project`, `metrics` and `image`). The flow accepts each station's token only with its allowlisted device ID (shown in Settings → Telemetry). TLS uses the IDF certificate bundle (DigiCert Global Root G2).
- **Google** (`apps-script/station/Code.gs`) otherwise, at `SCRIPT_URL` with `API_TOKEN`.

On Microsoft every call goes through Excel's *Run script*, which takes 15 to 35 s and counts against 1,600 calls a day shared with the dashboard. So the station pushes telemetry every 5 minutes instead of every minute, and it catches up on photos one at a time between events, without pulling the item list again. Settings and the status panel say "Excel" or "Sheets" to match. A 403 shows as "station not allowed (token or ID)".

## Screens

```mermaid
flowchart LR
  L["Loading"] --> S["Sign In"]
  S --> CI["Check In"]
  CI <--> CO["Check Out"]
  CI -.-> PIN["PIN Prompt"]
  CO -.-> PIN
  PIN --> SET["Settings (Overview / Bluetooth / Wi-Fi)"]
```

- **Loading.** The waves drift sideways, which is the only animation, as asked. Item photos are decoded while the progress bar fills ("12/23 Images Loaded").
- **Sign In.** Class chips come from the roster. Name and project are dropdowns; projects can belong to one class. Create Project opens the keyboard, adds the project at once and queues it for the Sheet.
- **Check In.** Every scan is a return. The screen shows the item's name, barcode, description and photo. Check In returns everything scanned.
- **Check Out.** The cart. Tap a row to see its photo, Remove takes it out, and Check Out borrows the lot.
- **Settings.** Asks for the PIN every time. Overview has the scanner, Wi-Fi and Sheets status, Force Sync, Low Power Mode and telemetry (battery first). The Bluetooth and Wi-Fi pages work as on the S3.

Screens switch instantly with no transitions. A scan before anyone signs in waits until someone does. Three minutes idle signs out, and one minute idle dims the backlight.

## Orientation

The UI runs in landscape (1280 × 720, the Figma design) or portrait (720 × 1280), either way up. Settings → Screen → Change cycles through Auto, Landscape, Portrait and the two flipped ones. The choice is remembered.

- **Auto** follows a motion sensor, like a phone. The device has to be tilted clearly toward one edge, within 30° of it, for 0.4 s; lying flat never turns it. Without a sensor, Auto keeps the last orientation.
- **The sensor** is optional, on the board's I2C bus (GPIO7/8, 3.3 V). `Motion` in `firmware/bess/main/Device.cpp` finds an MPU-6050/6500 family chip (0x68/0x69), an LSM6DS3/DSO, or a QMI8658 (0x6A/0x6B). Set how it's mounted with `IMU_PANEL_X/Y/Z` in `Config.h`. Every 10 s the boot log prints where it thinks "down" is.
- **Portrait layouts** have no Figma frames. They're the same parts stacked in one column, and their baked art is composed from the landscape frames' own layers by `tools/figma/make_assets.py` (top bar, wave, logo, gear, tabs moved; cards redrawn at their new size; your dot pattern stretched over the taller screen band by band).
- **Turning** rebuilds every screen for the new shape and goes back to the same page. Sign-in picks, the item on show, the cart, a half-typed password and an open dialog all come back. A 180° turn only redraws.
- **The display** turns with the PPA. `esp_lvgl_adapter` is patched for runtime rotation (`firmware/bess/components/esp_lvgl_adapter/PATCHED.md`). The touch panel reports raw panel coordinates and `main.cpp` maps them for each angle.
- **The backgrounds** are stored zlib-compressed: about 230 KB for all 12, instead of 11 MB. The set for the current orientation is inflated into PSRAM (about 4 MB) when the loading screen finishes, and again on each landscape/portrait turn.

`make -C simulator/bess test` checks the turning logic. `make -C simulator/bess shots` saves every screen both ways. In the interactive simulator, Tab turns the screen.

## Camera scanning

With the OV5647 on the board's CAMERA connector, Check In and Check Out get a **Camera** button. It opens a phone-style camera view: the live preview fills the screen, red corner brackets aim it, and a white sheet holds the shutter. The sheet is at the bottom in portrait and down the right side in landscape.

- **Scan** looks for a code for up to 2 s (`CAMERA_SCAN_WINDOW_MS`). The first code goes into the same queue as the Bluetooth scanner, so it's handled exactly like a scanner scan. The view stays open for the next item until Done. Nothing is decoded between presses.
- **Reads** EAN-13/8, UPC-A/E (as the 12 digits a scanner sends), Code 128/39/93, ITF, Codabar, DataBar and QR, at any angle. It uses ZXing-C++ 3.1.1 (`third_party/zxing-cpp`, Apache-2.0).
- **The camera** runs only while the view is open. It streams 800 × 640 at 50 fps through the P4's ISP (RGB565, auto exposure and white balance). The preview runs at about 25 fps, and decoding uses a separate lower-priority task. Both are on core 0.
- **If the preview is sideways or upside down**, change `CAMERA_ROTATION` in `Config.h` by 90 or 180.
- **Optional**, like the vibration motor and motion sensor: without a camera, or with `USE_CAMERA` false, the buttons don't appear. Settings → Telemetry → Add-ons lists what was found.

`make -C simulator/bess test` runs the real reader on synthetic camera pictures: turned, blurred, small, Code 128 and QR. The simulator's camera "sees" a fixture barcode.

## Battery

`BAT_ADC` (GPIO20) sees a third of the cell through R12 200K / R15 100K. `core/Battery.cpp` turns those samples into what's shown, and `make -C simulator/bess test` checks it against a simulated cell. There's no fuel gauge or charger status line, so these are estimates:

| Shown | How |
|---|---|
| Percent | LiPo resting-voltage curve, corrected for the load's sag (`BATTERY_IR_OHMS`) or the charger's push, slow-filtered, and only allowed to fall on battery and rise on charge |
| Status | Measuring for 2 minutes, then On battery / Charging / Charged / No battery, read from the voltage trend: plugging in makes it jump up, unplugging makes it drop |
| Health | Wear from charge cycles: 100% new, 80% at `BATTERY_RATED_CYCLES` |
| Cycles, lifetime | Every percent used on battery is counted (100 = one cycle), plus hours run on battery. Kept in `/data/battery.bin` |
| Time left | Learned from how fast the percent actually falls, separately for normal use and Low Power Mode. Starts from `BATTERY_DRAW_MW` until it has measured |

**Status bar:** icons only. The battery is a Tabler outline with the charge drawn inside it: black, or amber in Low Power Mode. While charging it's green with a bolt, and when charged it's completely full. At 10% or below it's a red sliver, and with no reading it's a grey outline (never "0%"). Warnings appear at 10% and 5%.

**Status panel:** tap the top-right icons. A read-only card shows four rows:
- **Battery:** percent and "Charging · about 45 min to full" / "estimating..." / "Charged" / "On battery · about 3h 50m left".
- **Wi-Fi:** network and signal, connecting, or offline.
- **Scanner:** name, connecting, or disconnected.
- **Sheets:** last sync, events waiting, or what's wrong.

A tap anywhere closes it, and Settings stays behind the PIN. The same figures go to the Metrics sheet.

**Charging, like a phone:** the cell voltage says little until the charger switches to topping up, so the percent climbs with time from where it was at plug-in, at the learned charge speed. Time-to-full appears after 3 minutes of steady charging and counts down. "Charged" means the top-up (about 35 min at 4.15 V and above) has finished. Each complete charge teaches the real speed (`BATTERY_CHARGE_MA` is only the first guess).

**Charging while off:** the board's charger (U19 ETA6098) takes USB 5 V from either USB-C port through the Q2/Q3 ideal diodes. The POWER key controller (U20, switching Q6) only switches the system rail after that. So the battery charges whenever a cable is in, on or off, with no firmware involved. With USB in, the board also runs from USB, not the battery.

**Too low to start:** at power-on the battery is read before the screen and radios load it. Below `START_MIN_VOLTS` (about 3%), an empty battery with a red sliver shows on black for 4 s. Then the screen goes dark and the board deep-sleeps, waking every 30 s to check for a charger without lighting the screen. A charger (its push on the cell) shows a green bolt and BESS starts, since USB powers it. So does the cell recovering past `START_RESUME_VOLTS`. Pressing POWER cuts power, and the next press starts over.

## Low Power Mode

Settings → Low Power Mode, or automatically at 20% on battery (it turns itself off again at 80% on charge if it came on that way; turning it off by hand sticks until the battery recovers). It is remembered across restarts.

- Screen at 45%, 10% after 15 s idle, off after 45 s. The first tap only wakes it, so nothing gets pressed in the dark. A scan wakes it too.
- 30 fps instead of 60.
- Wi-Fi radio in max modem sleep between beacons.
- Sheets sync every 15 minutes instead of 5, two photos per sync, telemetry every 10 minutes. Check-ins and check-outs still upload at once.
- Only the haptics that tell you something (success, error) play.

### One edge rule

Outlined controls get a `Theme::BORDER` (5 px) black outline. Filled red buttons have no outline. Cards and display boxes keep a 1 px soft line. The baked tab strip uses the same width, set by `BORDER` in `tools/figma/make_assets.py`. Change both together.

## Why it's fast

- **Baked art.** The background, the bottom wave, card bodies with their big soft shadows, the logo and the gear are flattened into one opaque RGB565 image per layout. The background is `design/Background.jpg`, the pink gradient already dithered into dots, copied pixel for pixel wherever nothing covers it; soft edges and shadows on top get Bayer dithering so they don't band. On the loading screen the wave's upper strip is transparent above the wave, so the dots stay still while it drifts. Shadows are the most expensive thing LVGL draws; here they cost a plain copy.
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
