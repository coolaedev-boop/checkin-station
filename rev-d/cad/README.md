# Rev D case

A one-piece printed case for the Waveshare ESP32-P4-WIFI6-Touch-LCD-5, a 3000 mAh 103665 LiPo and the ~28 mm square speaker that ships with the board: **74.4 × 130.6 × 22.8 mm**, plus a small printed POWER button.

- **Case:**
  - The cover glass drops in from the front and sits flush with the rim, with 0.25 mm clearance all round.
  - Four M2.5 × 16 countersunk screws go through the back straight into the board's own M2.5 standoffs. There are no inserts and no second shell.
  - The back edge has a 3.2 mm radius, and the inside follows it so the wall stays an even 1.6 mm.
  - "AVTF B.E.S.S" is debossed in the back and reads the right way up when you turn the device over in landscape.
- **Speaker:**
  - It lies face-down at the USB end on a 1.5 mm square seat frame, with ribs locating its far corners. The pocket is 28.8 mm square.
  - The speaker's own foam gasket sticks to the frame and seals a shallow chamber over the grille, so the sound goes out of the back rather than into the case.
  - It fires through a round grille of concentric holes in the back.
- **Haptics:** an X-axis LRA (linear resonant actuator) sits in a solid cradle at the far end, driven by a DRV2605L haptic driver on the shared I2C bus. See [Haptics](#haptics).
- **Battery:** it sits in a ribbed bay beside the 2×20 header, just past the speaker and well clear of the Wi-Fi antenna.
- **Stack height:** the macro reads it from Waveshare's model. The battery and the speaker each go as high as the lowest board part above them allows, and the floor goes under the lower of the two.
- **Lanyard loop:** Two flush 3.4 mm openings beside the charging port connect through a curved passage inside the end wall. Feed a thin wrist-strap tether into one opening and out the other.
- **USB-C:**
  - Only the board's **USB** (OTG) port is open. Its mouth sits 0.6 mm behind the floor of a shallow plug recess, so a normal cable seats fully.
  - The **USB TO UART** port is hidden behind a 0.8 mm skin. You can cut it out later with a hobby knife if you need it for flashing. To print it open, set `open_uart` = 1.
- **Side:**
  - **Power_button.stl** is a separate printed key. Its cap goes through the side wall, an inner flange stops it falling out, and a plunger presses the board's POWER switch.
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
- STEP files for each part, plus an assembly including the board;
- print-ready STLs;
- `validation.json`;
- the `render_*.png` images.

The current build has no overlaps with any part of Waveshare's model and passes every design rule. Clearances:

| Between | Clearance |
| --- | --- |
| Case and glass | 0.25 mm |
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
| Adafruit DRV2605L haptic driver (STEMMA QT) | 1 | [B0HS92J4K5](https://www.amazon.com/dp/B0HS92J4K5) | Any DRV2605L module about 18 × 26 mm or smaller fits the bay. |
| X-axis LRA, 15 × 8 × 3.8 mm, 2 V, 180 Hz (ELCOKITEX LRA-XA-HG180HZ) | 1 | [B0FJ5RFHDW](https://www.amazon.com/dp/B0FJ5RFHDW) | It moves along its 15 mm length. |
| 2.54 mm male pin header (straight, dual row) | 1 strip | [Amazon search](https://www.amazon.com/s?k=2.54mm+dual+row+male+pin+header) | Break off a 2 × 3 block for header pins 1–6. |
| 30 AWG silicone wire | – | [Amazon search](https://www.amazon.com/s?k=30+awg+silicone+wire) | Header to driver. |
| Medium CA glue (super glue) | – | [Amazon search](https://www.amazon.com/s?k=medium+viscosity+ca+glue) | Bonds the LRA rigidly into its cradle. |
| Thin double-sided foam tape | – | [TOOLSTAR foam B0CKZGWKWY](https://www.amazon.com/dp/B0CKZGWKWY) | Under the battery. The speaker already has its own foam gasket. |
| Kapton tape | 1 roll | [B006ZFNB2I](https://www.amazon.com/dp/B006ZFNB2I) | Over the board's back above the battery. |
| Bambu PLA Matte, black, 1.75 mm | about 40 g | [Amazon search](https://www.amazon.com/s?k=Bambu+Lab+PLA+Matte+charcoal+black) | PETG works too if the device will sit somewhere hot; PLA softens around 55 °C. |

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
- Glue the LRA into its cradle with a thin bead of CA glue on the floor and walls, with its leads out of the notch towards the driver.
- Don't use foam tape for the LRA. Foam soaks up the very motion you want to feel.
- Stick the driver board into its bay with thin double-sided tape.

## Print

`print/RevD_Case_A1.3mf` is a ready Bambu Studio project for a Bambu A1 with a 0.4 mm nozzle:
- **Plate:** one plate holding the case and one POWER button, on the textured PEI plate.
- **Filament:** Bambu PLA Matte.
- **Settings:** 0.16 mm Optimal with 3 walls, 20 % gyroid, 5 top and 4 bottom layers, no supports and no brim.
- **Estimate:** about 1 h 1 min and 39 g.

`print/RevD_Case_A1.gcode.3mf` is the same plate already sliced. After changing the CAD, run `print/make_bambu.sh` to rebuild both.

- **Case.stl:**
  - Print it back-face-down, as exported. The grille holes and the "AVTF B.E.S.S" lettering are in the first layers, so keep the textured plate clean for crisp letters.
  - No supports are needed. The button hole and the USB recess bridge, and the countersinks open towards the bed at 45°.
- **Power_button.stl:** the same part as before, so if your first print's button works, keep using it.

## Assemble

1. Push the POWER button into its hole from inside the case, flange inward.
2. Glue the LRA into its cradle and tape the driver board into its bay. Solder the LRA leads to the driver.
3. Solder 4 wires from the driver (VIN, GND, SDA, SCL) to a 2 × 3 male header block, matching the wiring table under Haptics. Plug the block into header pins 1–6 before the board goes in.
4. Peel the liner off the speaker's white foam gasket. Press the speaker gasket-down onto the seat frame over the grille, with its lead towards the button side.
5. Check the battery's polarity against the board's BAT silkscreen with a meter.
6. Tape the battery into its bay with its lead at the USB end. Put Kapton over the board's back above the battery.
7. Plug the battery into **BAT**, on the header side near the USB end. Plug the speaker into **SPK**, on the button side.
8. Lower the board in face-up and seat the glass flush with the rim. Hold the button in place while you do this. Tuck the leads into the gaps beside the speaker so they don't pinch.
9. Turn it over and fit the 4 × M2.5 × 16 screws. Make them snug, not tight: the standoffs are soldered to the board.
10. Press POWER: a short press turns it on, holding it for 2 s turns it off.

## Check before the final print

- **Speaker size (`spk_w`, `spk_l`, `spk_t`).** It's about 28 mm square, scaled from a photo next to the 36 × 65 mm battery. The pocket is 28.0 mm plus 0.4 mm clearance per side.
  - Check it with calipers. Anything from 27 to 28.5 mm works as-is.
  - The thickness is a guess of 7 mm. Anything up to about 9.5 mm fits without changing the case.
- **Battery size (`bat_w`, `bat_l`, `bat_t`):** check against the listing's 36 × 65 × 10 mm.
- **Board details confirmed** from Waveshare's labelled product photo:
  - POWER is the switch farthest from the microSD slot (`power_key` = 3).
  - USB is the lower port, nearer the header (`usb_otg_x`).
  - BAT is on the header side and SPK on the button side.
- **Charging:** Waveshare's docs only describe the USB TO UART port as a power input. Check that the USB port charges the battery on its own.
- **Flashing and the microSD card:**
  - With the UART port, BOOT, RESET and the card slot all closed, you need to take out the 4 screws to flash over serial, use BOOT or RESET, or swap the card.
  - Alternatively, cut out the UART skin.
  - If you want a card in it, insert it before you close the case.
