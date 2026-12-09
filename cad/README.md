[← Back to AVTF B.E.S.T. Root](../README.md)

# Rev D case

> [!TIP]
> **Just want to 3D print it?** Jump straight to [Print](#print) for ready-to-slice Bambu Studio `.3mf` projects (Camera or No-Camera, PLA or PETG, plus the TPU bumper), or open the interactive visual assembly guide at [`guide/index.html`](guide/index.html).

A two-part enclosure for the Waveshare ESP32-P4-WIFI6-Touch-LCD-5, a 3000 mAh 103665 LiPo and the ~28 mm square speaker that ships with the board:

- a two-tone **PLA or PETG case**, **74.8 × 131.0 × 22.8 mm**, plus a small printed POWER button. It comes in two versions: **with the rear camera** and **without it** (a plain back). Everything else is identical;
- a removable black **TPU bumper** that wraps it like a phone case: **80.1 × 136.3 × 26.1 mm** with the bumper on, measured over the grip ridges.

![Rev D with the bumper](out/render_front.png)

- **Case (PLA or PETG):**
  - **Two-tone:** the back half prints white, then a filament change turns the front half red. The change sits in a 0.5 mm parting groove that runs round the sides at mid-height, so the colour line is crisp.
  - **Screen:** the cover glass drops in from the front, a tight fit with only **0.05 mm** per side, and sits **flush with the rim**. The rim's outer edge is a 1.4 mm 45° chamfer that the bumper lip sits on, and a 0.3 mm lead-in round the pocket eases the glass in.
  - **Shape:** 2 mm walls, 5.1 mm plan corners, a 3.5 mm back edge and a 1.4 mm chamfered front edge.
  - **Screws:** four M2.5 × 16 countersunk screws go through the back straight into the board's own M2.5 standoffs, still with 4.8 mm of thread engagement. There are no inserts and no second shell.
  - **Logo:** "B.E.S.T" is debossed in the centre of the back. It reads the right way up when you turn the device over in landscape.
  - **PLA or PETG:** every print comes in both. PLA prints crisper and is easiest. PETG is tougher, less brittle in a drop, and copes with heat: PLA softens at about 55–60 °C, PETG at about 70 °C. Pick PETG if the device may sit in a hot car or a sunny window.
- **Bumper (TPU 95A):**
  - It stretches over the case. The front lip runs over the case's chamfered rim and **1 mm onto the glass**, and a band curls round the back edge. It comes off by peeling the lip back at a corner.
  - **No bezel:** from the front you see the black lip, then the glass. No red rim shows, and the lip seals the edge of the glass, so no light leaks out round the screen. It stays outside the LCD (2 mm clear at the sides, 0.5 mm at the USB end), so it covers nothing on the display.
  - **Screen protection:** the lip stands 2 mm above the glass, so the screen sits **2 mm below** the bumper face. The lip's inner edge slopes outwards, so edge swipes aren't blocked.
  - **Drops:** the sides are 2.2 mm thick, and four air-cushion pockets inside the corners absorb corner drops.
  - **Grips:** pads of 0.45 mm ridges at 1.6 mm spacing, tapering out at the top and bottom. The ridges run front to back, so they stop the device sliding down in your hand, and they print without support.
    - **Portrait:** a long pad in the middle of each long side, where your palm and fingers wrap.
    - **Landscape:** a pad on the long sides near all four corners, where your fingers curl round, plus a pad on each end under your palms.
    - Every pad stays clear of the POWER pad, the USB-C plug and the lanyard holes. Set `grip` = 0 for smooth sides.
  - **Back:** a 1.2 mm band holds the case back off the table. A window shows the white back, the logo, the camera and the grille, while the band covers the four screws. The same bumper fits both cases; on the no-camera case, the camera cut-out just shows the plain white back.
  - **Openings:** only the **USB** port is open, the full size of the case's plug recess so overmoulded plugs still seat. The bumper covers the **USB TO UART** port; take the bumper off to use it. Two small holes line up with the lanyard loop.
  - **USB-C dust plug:** a tethered plug, printed in one piece with the bumper.
    - It prints lying flat on a strap that runs out from the bottom of the USB end.
    - Fold the strap up the end wall and push the plug in. The strap sits in a 0.9 mm channel and the cap in a matching recess, so the closed plug is flush.
    - The stem fills the bumper's opening and reaches 1.3 mm into the case's plug recess, gripping it with 0.05 mm of interference. It stays 1 mm clear of the USB-C socket.
    - To open it, lift the pull tab at the fingernail notch above the plug. The strap keeps the plug attached.
  - **POWER:** the bumper is closed over the key. A raised pad with a locating dot sits on a 0.75 mm TPU membrane. Pressing the pad pushes the case's own button onto the switch. The pad rests 0.05 mm off the button, so it never presses on its own.
- **POWER button:** it stays in place with the board out.
  - The button is the cap, a thin spring arm and an anchor, printed in one piece lying flat. The cap is 8.2 × 2.9 mm, with 0.15 mm clearance in the wall.
  - The anchor drops into an open-topped slot in a block on the floor, towards the far end. With the cap in its hole, the button can't lift out of the slot, so lifting the board out or turning the case over leaves it where it is.
  - The arm is printed flat, so it bends along the layers rather than across them. It barely bends in use (0.2 % strain), so it won't fatigue. The switch's own spring pushes the cap back out.

  ![The POWER button in its holder](out/render_button_holder.png)

- **Speaker:**
  - It lies face-down at the USB end on a 1.5 mm square seat frame, with ribs locating its far corners. The pocket is 28.8 mm square.
  - The speaker's own foam gasket sticks to the frame and seals a shallow chamber over the grille, so the sound goes out of the back rather than into the case.
  - It fires through a round grille of concentric holes in the back.
- **Rear camera:** A tapered optical well opposite the speaker grille supports the OEM OV5647 housing. A 20 × 1 mm flat mineral crystal sits level with the back. The camera uses its native short flex. The housing and flex are photo-based envelopes pending a dry fit.
- **No-camera version (`Case_NoCam`):** the same case with a solid, plain back where the camera well and crystal were. Use it with a board that has no camera. The app's camera barcode scanning needs the camera version.

![The no-camera case](out/render_case_rear_nocam.png)

- **Haptics:** an X-axis LRA (linear resonant actuator) sits in a solid cradle at the far end, driven by a DRV2605L haptic driver on the shared I2C bus. See [Haptics](#haptics).
- **Battery:** it sits in a ribbed bay beside the 2×20 header, just past the speaker and well clear of the Wi-Fi antenna.
- **Stack height:** the macro reads it from Waveshare's model. The battery and the speaker each go as high as the lowest board part above them allows, and the floor goes under the lower of the two.
- **LED light cup:** the board's red LED (LED1) is on its underside at the USB end. A small cup round it, from the floor to just under the board, keeps its glow from leaking out round the screen or through the ports.
- **Lanyard loop:** Two flush 3.4 mm openings beside the charging port connect through a curved passage inside the end wall. Feed a thin wrist-strap tether into one opening and out the other.
- **USB-C:**
  - **Both** ports are open in the case: **USB** (OTG) and **USB TO UART**. Each mouth sits 0.6 mm behind the floor of a shallow plug recess, so a normal cable seats fully.
  - The bumper covers USB TO UART, so with the bumper on only USB shows. Take the bumper off to flash over serial. To close UART in the case again, set `open_uart` = 0.
- **Side:**
  - **Power_button.stl** is a separate printed key on a spring arm (see POWER button above). Its inner face presses the board's POWER switch.
  - That's the only opening on the side. The BOOT and RESET switches and the microSD slot are covered.
  - To reopen them, set `pin_hole_d` = 1.5 and `sd_slot` = 1.

`RevD_Case.FCMacro` builds everything natively in FreeCAD (tested headless on 1.1.4) from an editable **Params** sheet. It is built around Waveshare's own 3D model of the board (`ref/`), and checks every part against it.

## Use it

1. In FreeCAD, open **Macro ▸ Macros…**, set the user macro location to this folder, select `RevD_Case` and press **Execute**.
2. Change values in **Params** column B:
   - `STEP` rows (blue) were read from Waveshare's model.
   - `MEASURE` rows (orange) are things to check on your own parts.
3. Execute again with that document active. Every part and every file in `out/` is rebuilt.

Headless, from this folder (about 30 s):

```
/Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd -c "exec(open('RevD_Case.FCMacro').read())"
/Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd -c "exec(open('render.py').read())"
```

`ref/board_*.brep` were extracted from the vendor STEP by `ref/extract_board.py`. Run that once again if you replace the STEP.

`out/` contains:
- `RevD_Case.FCStd`;
- STEP files for each part (Case, Case_NoCam, Power_button, Bumper), plus an assembly including the board (camera version);
- print-ready STLs;
- `validation.json`;
- the `render_*.png` images. `render_sheet.png` shows the main views on one page, and `render_button_section.png` cuts through the POWER key.

The current build has no overlaps with any part of Waveshare's model or between the case, button and bumper, and passes every design rule. Clearances:

| Between | Clearance |
| --- | --- |
| Case and glass | 0.05 mm (a tight fit) |
| Bumper lip and glass | 0.05 mm (TPU, so it sits snug on the glass) |
| LED cup and the board | 0.12 mm |
| Bumper and case | 0.05 mm (TPU prints slightly fat, so it ends up snug) |
| Bumper POWER pad and the case's button | 0.05 mm |
| Button plunger and the POWER switch | 0.26 mm |
| Battery and the lowest board part above it | 0.30 mm |
| Battery and the header | 0.33 mm |
| Speaker top and the USB-C shells above it | 1.87 mm with a 7 mm speaker, so one up to about 9.5 mm thick still fits |

## Parts

| Part | Qty | Link | Notes |
| --- | --- | --- | --- |
| Waveshare ESP32-P4-WIFI6 5" touch board (no camera) | 1 | [B0GV3YMF7T](https://www.amazon.com/dp/B0GV3YMF7T) | The listing should name ESP32-P4-WIFI6-Touch-LCD-5. |
| ETWOWUP 3.7 V 3000 mAh LiPo, 103665 (36 × 65 × 10 mm), JST 1.25 plug | 1 | [B0H9GY4Y9X](https://www.amazon.com/dp/B0H9GY4Y9X) | Plugs straight into the board's **BAT** socket. Check polarity first: the silkscreen shows − towards the USB end and + towards the far end. |
| 8 Ω 2 W speaker, GH1.25 2-pin | 1 | Included with the board | Plugs into the **SPK** socket on the button side. |
| M2.5 × 16 countersunk (flat head) screws, DIN 965 or ISO 10642 | 4 | [Amazon search](https://www.amazon.com/s?k=M2.5+x+16mm+countersunk+flat+head+screws+stainless) | Use 16 mm, not 12: the back is deeper now. Don't go to 18 mm or longer. |
| Waveshare OV5647 flex camera from ESP32-P4-WIFI6-Touch-LCD-5-C | 1 | [OEM kit 33763](https://www.waveshare.com/esp32-p4-wifi6-touch-lcd-5.htm) · [Waveshare spare part inquiry](https://www.waveshare.com/help/contact.htm) | Camera case only. Kit SKU includes the screen. Request the camera alone for an existing screen. |
| Clear 20.0 mm × 1.0 mm flat mineral watch crystal | 1 | [Esslinger, select 20.0 mm](https://www.esslinger.com/watch-crystal-flat-round-standard-mineral-glass-crystal-1mm-thick/) | Camera case only. Seat it on a 0.10 mm adhesive-film ring cut to fit the rim. |
| Adafruit DRV2605L haptic driver (STEMMA QT) | 1 | [B0HS92J4K5](https://www.amazon.com/dp/B0HS92J4K5) | Any DRV2605L module about 18 × 26 mm or smaller fits the bay. |
| X-axis LRA, 15 × 8 × 3.8 mm, 2 V, 180 Hz (ELCOKITEX LRA-XA-HG180HZ) | 1 | [B0FJ5RFHDW](https://www.amazon.com/dp/B0FJ5RFHDW) | It moves along its 15 mm length. |
| 2.54 mm male pin header (straight, dual row) | 1 strip | [Amazon search](https://www.amazon.com/s?k=2.54mm+dual+row+male+pin+header) | Break off a 2 × 3 block for header pins 1–6. |
| 30 AWG silicone wire | – | [Amazon search](https://www.amazon.com/s?k=30+awg+silicone+wire) | Header to driver. |
| Medium CA glue (super glue) | – | [Amazon search](https://www.amazon.com/s?k=medium+viscosity+ca+glue) | Bonds the LRA rigidly into its cradle. |
| Thin double-sided foam tape | – | [TOOLSTAR foam B0CKZGWKWY](https://www.amazon.com/dp/B0CKZGWKWY) | Under the battery. The speaker already has its own foam gasket. |
| Kapton tape | 1 roll | [B006ZFNB2I](https://www.amazon.com/dp/B006ZFNB2I) | Over the board's back above the battery. |
| Bambu PLA Basic, white, 1.75 mm | about 33 g | [Amazon search](https://www.amazon.com/s?k=Bambu+Lab+PLA+Basic+white) | Case back half and the POWER button. |
| Bambu PLA Basic, red, 1.75 mm | about 11 g | [Amazon search](https://www.amazon.com/s?k=Bambu+Lab+PLA+Basic+red) | Case front half. |
| *or* Bambu PETG HF, white, 1.75 mm | about 32 g | [Amazon search](https://www.amazon.com/s?k=Bambu+Lab+PETG+HF+white) | For the PETG prints, in place of the PLA white. |
| *or* Bambu PETG HF, red, 1.75 mm | about 10 g | [Amazon search](https://www.amazon.com/s?k=Bambu+Lab+PETG+HF+red) | For the PETG prints, in place of the PLA red. |
| Bambu TPU 95A HF, black, 1.75 mm | about 33 g (bumper and USB-C plug) | [Amazon search](https://www.amazon.com/s?k=Bambu+Lab+TPU+95A+HF+black) | Bumper. Feed it from the external spool holder, not the AMS lite. Keep it dry. |

The MX1.25 pigtails and the M2.5 × 12 screws from the previous version are no longer needed.

## Haptics

The goal is a crisp, Apple-style click rather than a phone buzz. Three things make that happen.

**1. The right actuator.** The actuator is an **X-axis LRA**, so it pushes sideways, along the device's long axis. A Z-axis LRA or a coin motor pushes the back panel in and out like a speaker cone, which buzzes and makes noise. A sideways push moves the whole device in your hands, so it feels like a solid "tock". This is the same idea as Apple's Taptic Engine.

**2. A driver that can stop the actuator dead.** The **DRV2605L** runs the LRA in closed-loop mode:
- It tracks the actuator's real resonant frequency.
- It overdrives the first few cycles, so the click starts instantly.
- It actively brakes the mass, so the click stops instantly instead of ringing.

That fast start and fast stop is what separates a premium click from a buzzy one. The chip also has 123 built-in effects, plus a real-time mode for custom waveforms.

**3. A rigid mount that turns the whole case into the moving mass.**
- The LRA is glued into a solid cradle that sits directly on the floor.
- A spine joins the cradle to the end wall along the motion axis, so every push goes straight into the shell instead of flexing a thin panel.
- The cradle sits at the far end, under your right hand in landscape, where you feel it most.
- The speaker is sealed by its own gasket and the battery is taped down, so nothing else rattles.

**Wiring.** Header pins 1–6 are the 2 × 3 block at the far end of the 2 × 20 header.

| Header pin | Signal | To the DRV2605L |
| --- | --- | --- |
| 2 | 3V3 | VIN |
| 4 | SDA (GPIO7) | SDA |
| 5 | GND | GND |
| 6 | SCL (GPIO8) | SCL |
| 1, 3 | 5V | **Leave unconnected** |

- The LRA's two leads go to the driver's motor `+` and `−` pads. An LRA has no polarity.
- The driver's IN/TRIG pin stays unconnected; effects are triggered over I2C.
- The DRV2605L sits at address 0x5A, which is free on the board's bus. The bus already carries the GT911 touch controller (0x5D or 0x14), the ES8311 codec (0x18) and the ES7210 (0x40).

**Firmware plan.**
- **First boot:** run the DRV2605L auto-calibration once, in LRA mode, using library 6 (the LRA effects). The settings are rated voltage 2.0 Vrms and an overdrive clamp of about 2.6 V. Store the result in NVS (non-volatile storage).
- **Effects:**

| Event | Effect |
| --- | --- |
| Tap, button press | Sharp Click 100 % (effect 4) |
| Scroll or list detent | Sharp Tick (effect 24 or 26) |
| Toggle on / off | Strong Click (effect 1) / Soft Bump (effect 7) |
| Success | Tick, a 60 ms gap, then Strong Click |
| Error | Triple Click (effect 12) |
| Power on | Ramp Up Long Smooth (effect 82), then Strong Click |
| Sleep or power off | Ramp Down Long Smooth (effect 71) |

- Pair each haptic with a short speaker click, the way Apple pairs sound and touch.
- The 2 s hardware power-off may cut power before firmware can react. Whether a power-off haptic is possible depends on whether the firmware can see the POWER key first.

**Mounting.**
- Glue the LRA into its cradle with a thin bead of CA glue on the floor and walls, with its leads out through the notch.
- Don't use foam tape for the LRA. Foam soaks up the very motion you want to feel.
- Stick the driver board into its bay with thin double-sided tape.

## Print

Everything for the printer is in `print/`, one folder per version:

| Folder | What's in it |
| --- | --- |
| `print/Camera/PLA/` | The case **with** the rear camera, in PLA |
| `print/Camera/PETG/` | The case **with** the rear camera, in PETG |
| `print/NoCamera/PLA/` | The case **without** the camera (plain back), in PLA |
| `print/NoCamera/PETG/` | The case **without** the camera (plain back), in PETG |
| `print/Bumper/` | The bumper on its own. It fits every case. |
| `print/tools/` | The build script and the Bambu presets. You don't need to open these. |
| `print/Previous/` | The project you saved from Bambu Studio on 8 Dec, kept as it was. |

**Pick the folder for your version and material, and print its `…_Full_A1.3mf`** (for example `print/Camera/PETG/RevD_Camera_PETG_Full_A1.3mf`). Each is one Bambu Studio project for a Bambu A1 with a 0.4 mm nozzle and the textured PEI plate. It holds both prints, one plate each. The case is the same shape in PLA and PETG, and the bumper plate (TPU) is the same in all four.

In each folder:
- `…_Full_A1.3mf` has the case and POWER button on plate 1 and the bumper on plate 2.
- `…_CaseOnly_A1.3mf` has just plate 1, if you've already printed a bumper.
- Each `.gcode.3mf` is the same project already sliced, with Bambu's own A1 start and end G-code.

Neither plate needs supports or a brim.

**Filament slots in the project:**

| Slot | Filament | Used on |
| --- | --- | --- |
| 1 | Bambu PLA Basic or PETG HF, white | Plate 1: case back half and the POWER button |
| 2 | Bambu PLA Basic or PETG HF, red | Plate 1: case front half |
| 3 | Bambu TPU 95A HF, black | Plate 2: bumper and USB-C plug |

| Plate | What | Settings | Time | Filament |
| --- | --- | --- | --- | --- |
| 1 Case: PLA white and red | Case and POWER button | 0.16 mm, 3 walls, 20 % gyroid | about 1 h 32 min (1 h 29 min without the camera) | 33 g white, 10 g red |
| 1 Case: PETG white and red | Case and POWER button | 0.16 mm, 3 walls, 20 % gyroid | about 1 h 33 min (1 h 30 min without the camera) | 32 g white, 10 g red |
| 2 Bumper: TPU 95A black | Bumper with grips and the USB-C plug | 0.20 mm, 4 walls, solid | about 1 h 36 min | 36 g TPU |

**Plate 1:**
- The plate switches from white to red at the layer listed as **11.56 mm** on the layer slider. That's the first layer above the parting groove's centre. The button lies flat and finishes below that height, so it comes out white.
- **With an AMS lite,** load white and red in the slots you map to filaments 1 and 2. The change is automatic.
- **Without an AMS,** right-click the change at 11.56 mm in Bambu Studio, swap it for a **Pause**, and change the filament by hand when the printer stops.
- Print the case back-face-down and the button on its flat inner face, as laid out. The grille holes and the logo are in the first layers, so keep the plate clean for crisp letters.

**Plate 2:**
- When you send it, map filament 3 to the **external spool**. TPU doesn't go through the AMS lite.
- Dry the TPU first, since wet TPU strings and prints oversize.
- Print it back band down, as laid out. The USB-C plug prints flat on its strap beside the bumper. The front lip's underside is a short overhang (1.6 mm past the chamfer) that prints without support.
- If the bumper is too tight to stretch on, raise `bump_fit` to 0.15. If it's loose, set it to 0.
- If the plug is too stiff to push in, set `plug_grip` to 0. If it falls out, set it to 0.1.

The project shows the plates' estimates and the colour change as you've set them, so check them in Bambu Studio before printing.

After changing the CAD, run `sh print/tools/make_bambu.sh` to rebuild every folder.

## Assemble

1. **Fit the POWER button:** hold it by the cap with the anchor pointing down, towards the far end. Slide the anchor down into its slot on the side wall, flexing the arm so the cap clears the wall. Line the cap up with its hole and let go: it springs into place. It stays there from now on.
2. Glue the LRA into its cradle and tape the driver board into its bay. Solder the LRA leads to the driver.
3. Solder 4 wires from the driver (VIN, GND, SDA, SCL) to a 2 × 3 male header block, matching the wiring table under Haptics. Plug the block into header pins 1–6 before the board goes in.
4. Peel the liner off the speaker's white foam gasket. Press the speaker gasket-down onto the seat frame over the grille, with its lead towards the button side.
5. Check the battery's polarity against the board's BAT silkscreen with a meter.
6. Tape the battery into its bay with its lead at the USB end. Put Kapton over the board's back above the battery.
7. **Camera case only:** with battery and USB power disconnected, seat the camera flex in the board's CAMERA latch. Lower the board for a dry fit. Confirm the head sits on the optical well without pulling the flex, then lift the board out.
8. Plug the speaker into SPK and the battery into BAT. Lower the board face-up, keeping it level, until the glass sits flush with the rim. The glass is a tight fit, so ease it down evenly and don't force one corner. Tuck the wires away from the camera and POWER key.
9. Turn it over and fit the 4 × M2.5 × 16 screws. Make them snug, not tight: the standoffs are soldered to the board.
10. Press POWER briefly to turn the device on. Hold POWER for 2 seconds to turn it off. On the camera case, check the camera preview with the crystal dry-fitted. If all four image corners are clear, bond the crystal around its rim using a 0.10 mm adhesive ring and seat it level with the back.
11. **Fit the bumper:**
    - Seat the USB end first, lining up the USB-C opening and the two lanyard holes.
    - Roll the lip over the rim and onto the edge of the glass along both long sides, then stretch it over the far end.
    - Run a thumb round the lip so it sits evenly.
    - Press the POWER pad: you should feel the key click through it.
    - To take the bumper off, push the case out through the back window, starting at a corner.
12. To fit a lanyard, thread it in through one bumper hole and out of the other. It passes through the case's loop on the way.
13. **Close the USB-C plug:**
    - Fold the strap up round the bottom edge into its channel.
    - Push the plug into the port until the cap sits flush.
    - Run a finger up the strap to seat it.
    - The first fold is the stiffest; TPU loosens up after a few.

## Check before the final print

- **Glass fit.** The glass now has only 0.05 mm clearance per side, a deliberately tight fit. Print the case once and drop the board in before the final colour print. If the glass won't go in, set `glass_gap` to 0.08 and rebuild. PETG tends to print a touch tighter than PLA, so it's the one more likely to need that. The bumper lip hides the gap either way.
- **POWER button.** Check the cap clicks the switch with the bumper on. If it presses too early or not at all, change `btn_gap` (0.25 mm now) by 0.1 mm at a time.

- **Camera fit.** The STEP locates the CSI socket. Scaling [Waveshare’s installed-camera photo](https://www.waveshare.com/img/devkit/ESP32-P4-WIFI6-Touch-LCD-5/ESP32-P4-WIFI6-Touch-LCD-5-C-5.jpg) against the 112 mm screw spacing places the lens at approximately Y = 51.4 mm, X = 0 mm. Confirm the lens centre, barrel diameter, housing shoulder and flex reach on your actual module. The camera rows marked MEASURE in Params control these estimates. Set the shoulder height so the board seats without pressing the lens or pulling the flex.
- **Speaker size (`spk_w`, `spk_l`, `spk_t`).** It's about 28 mm square, scaled from a photo next to the 36 × 65 mm battery. The pocket is 28.0 mm plus 0.4 mm clearance per side.
  - Check it with calipers. Anything from 27 to 28.5 mm works as-is.
  - The thickness is a guess of 7 mm. Anything up to about 9.5 mm fits without changing the case.
- **Battery size (`bat_w`, `bat_l`, `bat_t`):** check against the listing's 36 × 65 × 10 mm.
- **Board details confirmed** from Waveshare's labelled product photo:
  - POWER is the switch farthest from the microSD slot (`power_key` = 3).
  - USB is the lower port, nearer the header (`usb_otg_x`).
  - BAT is on the header side and SPK on the button side.
- **Charging:** both USB-C ports feed the charger (schematic: H1/H2 VBUS → Q2/Q3 ideal diodes → VCC'_5V → U19 ETA6098), ahead of the POWER switch (U20/Q6), so the open **USB** port charges the battery with the device on or off. Still worth one bench check with a USB power meter.
- **Flashing and the microSD card:**
  - To flash over serial, take the bumper off: the UART port is open in the case.
  - BOOT, RESET and the card slot are closed, so you need to take out the 4 screws to use BOOT or RESET, or swap the card.
  - If you want a card in it, insert it before you close the case.
