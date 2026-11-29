# Portable Smart Barcode Terminal
## Complete Project Context, Technical Specifications & Development Instructions

**Current revision:** Rev D  
**Project status:** Hardware planning, industrial design, software architecture and prototype development  
**Target platform:** ESP32-P4  
**Development environment:** T3 Code with AI-assisted development  
**Primary programming language:** C++  
**UI design environment:** Figma  
**Mechanical design environment:** FreeCAD  

---

# 1. Project Overview

I am developing a custom, premium, battery-powered handheld smart device that combines a high-resolution capacitive touchscreen, a barcode scanner, wireless connectivity, local data processing and a modern graphical interface.

The device should feel like an actual consumer electronics product rather than a traditional DIY electronics project or industrial development board.

The product should be portable, relatively thin, lightweight, comfortable to hold, visually appealing, responsive and durable enough for everyday use.

The device will include its own custom graphical application environment, designed primarily in Figma and translated into native embedded software using AI coding agents.

The goal is to achieve a smartphone-inspired user experience while operating within the hardware and power constraints of an ESP32-P4.

The device is not intended to run Android, Linux, iOS or a general-purpose desktop operating system.

Instead, it should run a lightweight custom embedded application environment built using ESP-IDF, FreeRTOS, LVGL and hardware-assisted graphics rendering.

The exact product-specific application functionality will be specified separately. Do not invent business requirements or barcode workflows that have not been explicitly provided.

---

# 2. Primary Project Goals

The finished device should provide:

- A sharp, high-resolution touchscreen.
- Smooth and responsive graphical interfaces.
- SVG-based graphics and scalable icons.
- Modern UI animations and page transitions.
- Transparency and translucent graphical elements.
- Optimized glassmorphism and blur effects.
- Hardware-assisted graphical composition.
- Integrated barcode scanning.
- Wi-Fi connectivity.
- Bluetooth Low Energy connectivity.
- Rechargeable battery operation.
- Battery voltage and percentage monitoring.
- USB-C charging.
- Physical push-on, push-off power control.
- Wireless OTA firmware updates.
- Local asset storage.
- Audio feedback and a startup chime.
- Reliable sleep and power management.
- A premium custom-designed enclosure.
- A reinforced lanyard attachment point.
- Easy servicing and replacement of internal components.

The device should prioritize efficiency, reliability and visual quality over unnecessary computational complexity.

---

# 3. Development History

## Rev A — Original ESP32-S3 Design

The original concept used:

- Adafruit ESP32-S3 Feather.
- Separate Hosyond 4-inch touchscreen.
- ST7796S SPI display controller.
- FT6336U capacitive touch controller.
- 2500 mAh lithium-polymer battery.
- Physical slide switch.
- Separate wake button.
- Custom two-piece enclosure.

The original enclosure measured approximately:

- Height: 116 mm.
- Width: 76 mm.
- Thickness: 21.4 mm.

This design was abandoned as the primary architecture because the ESP32-S3 and SPI display interface would limit advanced graphics performance.

## Rev B — Slimmer ESP32-S3 Design

Rev B introduced:

- Unexpected Maker FeatherS3[D].
- 16 MB flash.
- 8 MB PSRAM.
- A 14-pin, 0.5 mm pitch FPC display breakout.
- Removal of the bulky display pin header.
- Removal of the dedicated wake button.
- A premium recessed power slider.
- Improved USB-C port placement.

The enclosure measured approximately:

- Height: 120 mm.
- Width: 74 mm.
- Thickness: 19.8 mm.

This revision was also superseded by the ESP32-P4 architecture.

## Rev C — ESP32-P4 Graphics Upgrade

Rev C moved to an integrated Waveshare ESP32-P4 touchscreen development board.

This significantly simplified the hardware architecture by integrating the processor, display, touchscreen, wireless connectivity, audio, power management and storage interface.

The initial enclosure measured:

- Height: 135 mm.
- Width: 79 mm.
- Thickness: 25.5 mm.

The thickness was intentionally conservative because the full board assembly depth had not been physically measured.

## Rev D — Integrated Barcode Scanner

Rev D is the current mechanical design direction.

The device is now a landscape-oriented handheld terminal with:

- A large touchscreen on the left.
- A dedicated enclosed barcode scanning compartment on the right.
- A premium latching power button on the top edge near the scanner.
- USB-C on the left edge.
- A lanyard attachment beside the USB-C port.
- A removable rear cover.
- A replaceable scanner optical panel.

Two enclosure configurations were generated:

**Compact scanner transplant configuration:**

- Width: 202 mm.
- Height: 88 mm.
- Thickness: 34 mm.

**Complete scanner configuration:**

- Width: 224 mm.
- Height: 198 mm.
- Thickness: 102 mm.

The compact configuration is the preferred direction.

However, its scanner mounting dimensions are provisional and require measurements of the actual internal NETUM scanner components.

The complete-scanner configuration is oversized and does not represent the desired final product.

---

# 4. Current Hardware Platform

## 4.1 Main Development Board

The selected main development board is:

**Waveshare ESP32-P4-WIFI6-Touch-LCD-5**

Amazon:

https://www.amazon.com/s?k=Waveshare+ESP32-P4-WIFI6-Touch-LCD-5

Manufacturer:

https://www.waveshare.com/esp32-p4-wifi6-touch-lcd-5.htm

Documentation:

https://www.waveshare.com/wiki/ESP32-P4-WIFI6-Touch-LCD-5

The version without the additional camera module is preferred unless a future feature requires the camera.

### Expected hardware specifications

- ESP32-P4 main processor.
- Dual-core high-performance RISC-V architecture.
- Low-power processor subsystem.
- Approximately 360–400 MHz maximum CPU frequency, depending on silicon revision.
- 32 MB PSRAM.
- 32 MB flash storage on the selected board configuration.
- Hardware Pixel Processing Accelerator (PPA).
- DMA-based graphics and memory-transfer capabilities.
- Hardware JPEG decoding.
- MIPI DSI display interface.
- SDIO microSD interface.
- Audio interface and integrated audio codec.
- Integrated speaker amplifier.
- Wireless connectivity through an ESP32-C6 coprocessor.
- Wi-Fi 6.
- Bluetooth Low Energy.
- USB-C connectivity.
- Integrated lithium battery charging and power-management circuitry.
- Onboard momentary power button.

The coding agent must verify all specifications against the exact board SKU, PCB revision, schematic, BSP and silicon revision before implementing drivers.

Do not assume every ESP32-P4 development board exposes the same pins or peripherals.

## 4.2 Display

The selected display is integrated into the Waveshare board.

Specifications:

- Display size: 5 inches.
- Technology: IPS LCD.
- Resolution: 720 × 1280.
- Application orientation: Landscape, 1280 × 720.
- Approximate pixel density: 294 PPI.
- Capacitive touchscreen.
- MIPI DSI connection.
- Display refresh target: 60 Hz.

Published mechanical dimensions discussed previously:

- Glass panel: 70.7 × 126.9 mm.
- PCB: 64.5 × 118.5 mm.

These dimensions must be checked against the actual purchased board before finalizing the enclosure.

The display should be mounted horizontally in the finished device.

Touch coordinates must be transformed appropriately when switching from the display's native portrait orientation to landscape.

The previous 4-inch Hosyond SPI touchscreen is no longer part of the current architecture.

Do not design around its ST7796S controller, SPI wiring or 14-pin FPC breakout.

## 4.3 Graphics Hardware

The ESP32-P4 does not have a conventional programmable desktop or mobile GPU.

Instead, it offers dedicated graphics-related acceleration hardware that can improve supported operations such as:

- Image scaling.
- Image rotation.
- Alpha blending.
- Pixel fills.
- Image composition.
- JPEG decoding.
- Framebuffer transfers.
- Color-format conversion where supported.

The application should use these capabilities through ESP-IDF and LVGL wherever the supported hardware paths are beneficial.

Do not assume support for arbitrary programmable GPU shaders.

Do not assume every LVGL operation is hardware accelerated.

---

# 5. Barcode Scanner

## 5.1 Selected Scanner

The barcode scanner I already have or intend to integrate is:

**NETUM NT-1228BC Bluetooth Wireless Handheld Barcode Scanner**

Amazon:

https://www.amazon.com/dp/B07CBRTWS5

Previously identified published external dimensions:

- Approximately 170 × 75 × 90 mm.
- Approximately 186 g.

The scanner is a full pistol-grip handheld scanner, not a compact OEM barcode scanning engine.

The scanner reportedly supports:

- Bluetooth connectivity.
- USB connectivity.
- 2.4 GHz wireless connectivity.
- Automatic scanning modes.
- Supported 1D barcode formats.

Its exact wireless profiles, scan-engine technology and capabilities must be verified against the actual unit and its manual.

Do not assume QR codes or other 2D barcode formats are supported.

## 5.2 Compact Scanner Integration

The intended product design requires removing the factory scanner housing and potentially integrating its internal components into the right-side scanner compartment.

Potential components include:

- Optical scanning engine.
- Scanner processing PCB.
- Illumination assembly.
- Internal connectors.
- Scanner battery.
- Wireless electronics.
- Original trigger or control circuitry.

The current provisional internal scanner envelope is:

- Width: 54 mm.
- Height: 42 mm.
- Depth: 25 mm.

These are placeholder dimensions, not confirmed measurements of the NETUM internals.

The compact enclosure must not be treated as physically compatible until the scanner has been inspected and measured.

Maintain the scanner's original optical alignment.

Do not independently modify laser optics, illumination circuitry or safety mechanisms. Preserve the original optical assembly and protective components wherever possible.

If transplanting the scanner is impractical, consider an actual OEM UART or USB barcode scanning module as an alternative, but do not change the selected hardware without approval.

## 5.3 Barcode Scanner Communication

The preferred initial communication architecture is Bluetooth, assuming the scanner's actual BLE profile is compatible.

Potential integration methods include:

1. Bluetooth HID.
2. Bluetooth Low Energy HID over GATT.
3. A vendor-specific BLE GATT service.
4. USB HID keyboard input.
5. A supported serial communication method, if available.

The exact available methods must be experimentally verified.

Potential data flow:

NETUM Scanner  
→ Wireless or wired communication  
→ ESP32-P4 application  
→ Barcode input service  
→ Barcode validation and normalization  
→ Product-specific application logic  
→ UI update and audio feedback

The ESP32-C6 coprocessor must be investigated to determine whether the board's ESP-Hosted configuration exposes the necessary Bluetooth host functionality.

Do not assume Bluetooth Classic support.

The ESP32-P4 itself does not contain the wireless radio.

If the required Bluetooth profile cannot be supported through the onboard wireless coprocessor, investigate USB HID host integration.

## 5.4 Barcode Input Service

Implement the scanner integration behind a hardware-independent interface.

Potential interface responsibilities:

- Initialize scanner transport.
- Discover compatible devices.
- Pair and unpair devices.
- Reconnect automatically.
- Receive decoded barcode data.
- Validate input length and format.
- Handle terminator characters.
- Buffer incoming HID or serial events.
- Prevent unintended duplicate scans.
- Report scanner connection status.
- Expose scanner battery status if supported.
- Trigger application events.
- Trigger successful or unsuccessful scan audio feedback.

The service must not directly manipulate LVGL objects from an arbitrary background task.

Use a thread-safe event queue or equivalent UI event-dispatch mechanism.

---

# 6. Battery and Power Management

## 6.1 Battery

The current planned battery is:

- Single-cell lithium-polymer.
- Nominal voltage: 3.7 V.
- Capacity: 2500 mAh.
- Integrated battery protection circuitry.
- Flat rechargeable pouch-cell form factor.

Amazon:

https://www.amazon.com/s?k=protected+3.7V+2500mAh+LiPo+battery

The previously discussed Adafruit battery reference measured approximately:

- 60 × 50 × 7.3 mm.

Actual battery dimensions depend on the specific purchased battery.

Do not assume that all batteries marketed as 2500 mAh have identical dimensions, charge limits or discharge-current capabilities.

The battery must support the peak current demands of the complete system, including the processor, screen, wireless radio and audio.

Verify:

- Maximum charging current.
- Maximum continuous discharge current.
- Peak discharge current.
- Connector type.
- Connector polarity.
- Protection circuit behavior.
- Charging voltage.
- Compatibility with the Waveshare board.

## 6.2 Battery Life

The approximate initial target is 4–8 hours of active operation.

This is an engineering estimate, not a measured benchmark.

A 2500 mAh, 3.7 V battery has approximately 9.25 Wh of nominal stored energy.

Assuming 85% usable energy:

- At 1 W average device consumption: approximately 7.9 hours.
- At 1.5 W: approximately 5.2 hours.
- At 2 W: approximately 3.9 hours.
- At 2.5 W: approximately 3.1 hours.

Additional scanner power consumption may reduce runtime if the scanner shares the main battery.

The scanner may initially retain its own independent battery.

The firmware should provide configurable:

- Automatic brightness reduction.
- Screen-off timeout.
- CPU frequency scaling where supported.
- Wi-Fi power management.
- Bluetooth power management.
- Peripheral power management.
- Low-battery warnings.
- Critical-battery shutdown behavior.
- Reduced-performance battery-saving mode.

Measure actual current consumption before making battery-life claims.

## 6.3 Battery Monitoring

The proposed external battery monitor is:

**MAX17048 lithium battery fuel gauge**

Amazon:

https://www.amazon.com/s?k=MAX17048+battery+fuel+gauge+module

Expected capabilities:

- Battery voltage measurement.
- Estimated battery state of charge.
- I2C communication.
- Low-battery alerts where supported.

Typical I2C address:

0x36

The module should sense the battery voltage and communicate with the main processor through an available I2C bus.

Verify whether the selected Waveshare board already includes a suitable battery monitor before purchasing or installing this module.

Also verify the actual breakout module's voltage requirements and pull-up configuration.

The battery monitor does not replace the battery protection circuit or charging controller.

## 6.4 USB-C

The enclosure should provide premium-looking USB-C access on the left edge of the device.

The desired appearance is:

- Nearly flush connector opening.
- Rounded rectangular port.
- Minimal visible gaps.
- Proper cable insertion clearance.
- Reinforcement against insertion forces.
- No excessively recessed connector.

The Waveshare board reportedly includes two USB-C ports.

Their individual charging, programming, USB-device and USB-host capabilities must be verified.

A short panel-mounted USB-C extension may be necessary to achieve the desired external port placement.

Amazon:

https://www.amazon.com/s?k=short+USB+C+panel+mount+extension+cable

Do not assume a generic USB-C extension supports all required charging and data functions.

The final design must preserve access to firmware recovery or flashing interfaces.

## 6.5 Physical Power Button

The desired external power button is a mechanically latching push-on, push-off button.

Behavior:

- First press: button remains depressed.
- Second press: button releases.
- Position: top edge of the enclosure, near the barcode scanner side.
- Appearance: premium black or graphite metal.
- Mounting: recessed or nearly flush.

Suggested button:

12 mm self-locking metal latching push button.

Amazon:

https://www.amazon.com/s?k=12mm+black+latching+push+button+power+switch

Current Rev D CAD includes:

- Approximately 12.2 mm mounting bore.
- Approximately 16.2 mm shallow head recess.

These dimensions must be checked against the exact selected button.

### Critical electrical requirement

The Waveshare board uses a momentary onboard power-control button.

A mechanically latching switch cannot simply be connected across that momentary input.

Doing so may continuously assert the power-button signal and cause unintended shutdown or startup behavior.

The coding agent must investigate an appropriate hardware solution, which may include:

- A dedicated power-control IC.
- A load-switch circuit.
- A low-power supervisory controller.
- A latching-switch state detection circuit.
- A circuit that generates appropriate momentary pulses for the original power controller.

The design should support orderly application shutdown and avoid interrupting writes to persistent storage.

The charging circuit must remain functional when the device is switched off if supported by the hardware architecture.

The physical latching state should correspond to the actual device power state whenever practical.

Do not consider this feature complete until the electrical implementation has been designed and tested.

There is no separate wake button in the current design.

---

# 7. Audio

The device only requires lightweight audio functionality.

Expected sounds:

- Startup chime.
- Successful barcode scan sound.
- Error or unsuccessful scan sound.
- Optional interaction feedback.
- Optional notification sound.

The device is not intended to store a large music library.

The Waveshare board reportedly includes:

- ES8311 audio codec.
- I2S audio interface.
- Speaker amplifier.
- Speaker connector.
- Microphones.

A speaker may already be included with the development board package.

Previously discussed speaker specification:

- 8 ohms.
- 2 watts.

Verify the supported speaker impedance and power rating against the exact board documentation.

If necessary:

https://www.amazon.com/s?k=8+ohm+2W+mini+speaker

Implement an audio service capable of:

- Loading short sound assets.
- Playing sounds asynchronously.
- Adjusting volume.
- Muting UI feedback.
- Handling overlapping sound requests.
- Avoiding interference with UI rendering.

Prefer small PCM/WAV or another efficiently supported audio format.

Use buffered audio playback.

Audio processing must not block the UI thread.

---

# 8. Storage and Memory

## 8.1 Persistent Storage

I already own a 128 MB microSD card.

The project does not require 16 GB or 128 GB of storage.

The existing 128 MB card should be tested before purchasing additional storage.

If the card is incompatible, too slow, or insufficient, a 2 GB card is more than enough for the intended application.

Potential storage contents:

- SVG icons.
- SVG illustrations.
- Fonts.
- Selected high-resolution images.
- Wallpapers.
- Cached raster graphics.
- Startup chime.
- A small number of sound effects.
- Local application data.
- User preferences.
- Optional debug logs.

Representative storage budget:

- SVG assets: 1–5 MB.
- Fonts: 1–3 MB.
- Compressed images: 10–40 MB.
- Sound assets: under 2 MB.
- Application data: dependent on future requirements.
- Remaining storage: reserve for growth.

Actual requirements must be calculated from real assets.

The existing 128 MB card may need FAT16 formatting.

Verify compatibility using the manufacturer's SD card example.

Do not format an existing card without backing up its contents and obtaining approval.

## 8.2 Onboard Flash

The expected onboard flash capacity is 32 MB.

Use flash for:

- Bootloader.
- Partition table.
- Application firmware.
- OTA application partitions.
- Essential startup assets.
- Recovery functionality.
- Persistent configuration.
- Small internal filesystem if necessary.

The firmware should boot and provide essential diagnostic functionality even if the microSD card is missing or corrupted.

Design the partition table based on actual flash capacity and compiled firmware size.

Reserve sufficient space for two OTA application slots and associated metadata.

## 8.3 PSRAM

The expected PSRAM capacity is 32 MB.

Use PSRAM for:

- Display framebuffers.
- Cached rasterized SVG assets.
- Decoded images.
- Temporary graphics layers.
- Blur buffers.
- UI object-related data where appropriate.
- Larger application allocations.
- Image decoding workspace.

Some DMA buffers and timing-critical allocations may require internal SRAM instead.

Use ESP-IDF memory capability allocation APIs appropriately.

Do not assume all PSRAM memory is directly compatible with every DMA or display operation.

## 8.4 Graphics Memory Estimates

At 1280 × 720:

- RGB565 framebuffer: approximately 1.76 MiB.
- Double RGB565 framebuffer: approximately 3.52 MiB.
- RGBA8888 framebuffer: approximately 3.52 MiB.
- Full-screen 32-bit temporary layer: approximately 3.52 MiB.
- Decoded 1920 × 1080 RGBA image: approximately 7.91 MiB.
- 256 × 256 RGBA icon: 256 KiB.
- 64 × 64 RGBA icon: 16 KiB.
- 320 × 180 RGBA blur buffer: approximately 225 KiB.

Implement memory budgeting early.

Avoid loading large quantities of decoded full-resolution images simultaneously.

Compressed image storage capacity and decoded working-memory requirements are separate concerns.

## 8.5 Asset Cache

Implement an asset caching system that:

- Loads assets asynchronously when possible.
- Rasterizes SVG assets at their requested dimensions.
- Caches frequently used rasterized results.
- Reuses decoded image buffers.
- Avoids unnecessary SD card reads during animation.
- Supports eviction using a suitable policy such as LRU.
- Reports memory consumption.
- Releases assets when screens are destroyed or caches exceed their budgets.
- Prevents uncontrolled fragmentation.
- Handles missing and corrupted files gracefully.

Essential fonts, icons and boot assets should remain available even without the SD card.

---

# 9. Software Technology Stack

The preferred software stack is:

- ESP-IDF.
- C++.
- FreeRTOS.
- LVGL 9.x.
- ThorVG or supported LVGL SVG rendering.
- ESP32-P4 PPA hardware acceleration.
- DMA-based graphics transfers.
- Native MIPI DSI display drivers.
- Board-specific touchscreen driver.
- FatFS.
- NVS.
- ESP-IDF networking APIs.
- ESP-Hosted wireless integration where applicable.
- ESP HTTPS OTA.
- SDL-based desktop simulator.
- CMake.
- Git.

Select mutually compatible versions rather than automatically choosing the newest release of every dependency.

The Waveshare board support package and manufacturer examples should be the initial source of truth for hardware initialization.

## 9.1 Why Linux Was Rejected

Raspberry Pi Compute Module 4, Compute Module 5 and Radxa Zero 3W were considered.

They provide more powerful programmable GPUs and could potentially support advanced Rive rendering.

However, they introduce:

- Higher power consumption.
- More heat.
- Additional charging and power-management hardware.
- More complex shutdown behavior.
- Greater hardware cost.
- Longer boot times.
- Larger enclosure requirements.

The project does not need the full capabilities of Linux.

The ESP32-P4 is the current preferred balance between graphics capability, cost, power consumption and portability.

## 9.2 Rive

Rive was initially considered for animations and advanced effects.

It is no longer a primary requirement.

Do not build the architecture around the Rive runtime.

Instead, use:

- SVG graphics.
- Native LVGL UI components.
- Custom C++ animation systems where necessary.
- Cached rasterized assets.
- Hardware-assisted composition.

---

# 10. Figma Design Workflow

I intend to design the complete application interface in Figma before translating it into embedded software.

The Figma design may include:

- Complete screens.
- Reusable components.
- Navigation flows.
- Component variants.
- Interactive states.
- SVG icons.
- Typography.
- Colors.
- Gradients.
- Transparency.
- Shadows.
- Glassmorphism.
- Animations.
- Smart Animate transitions.
- Button feedback.
- Scrolling behavior.
- Modal dialogs.
- Loading states.

The AI coding agent should use Figma MCP or another appropriate design extraction workflow to inspect the design and generate native C++/LVGL implementations.

The implementation must not simply display screenshots of the Figma screens.

Interactive elements should remain real, reusable, functional UI components.

Rasterized assets are appropriate for expensive decorative effects, but not as replacements for the entire application interface.

## 10.1 Figma File Organization

Recommended structure:

### 01 — Foundations

- Color variables.
- Typography styles.
- Spacing tokens.
- Corner radius tokens.
- Opacity tokens.
- Shadow definitions.
- Animation duration tokens.
- Easing curves.

### 02 — Components

- Buttons.
- Toggle switches.
- Sliders.
- Text fields.
- Navigation elements.
- Status indicators.
- Cards.
- Modal dialogs.
- Lists.
- Loading indicators.

### 03 — Screens

- Boot screen.
- Main application screen.
- Scanner status interface.
- Settings.
- Wi-Fi configuration.
- Bluetooth configuration.
- Battery information.
- Firmware update screen.
- Error and recovery screens.
- Product-specific application screens to be defined later.

### 04 — Motion

- Screen transitions.
- Component transitions.
- Button press animations.
- Modal presentation.
- Swipe gestures.
- Loading animations.
- Scan feedback animations.

### 05 — Assets

- SVG icons.
- Illustrations.
- Wallpapers.
- Raster graphics.
- Fonts.
- Audio references.

## 10.2 Design Resolution

The application should be designed in landscape at:

1280 × 720.

The UI framework should still support display rotation where practical.

Use consistent naming and reusable components.

Avoid unnecessary deeply nested design layers.

Document the target behavior of all important interactions.

## 10.3 Animation Translation

Figma Smart Animate interactions may not be completely extractable through MCP.

For important transitions, document:

- Starting state.
- Ending state.
- Trigger.
- Duration.
- Easing function.
- Position changes.
- Scale changes.
- Rotation changes.
- Opacity changes.
- Corner radius changes.
- Layer order changes.
- Whether the transition can be interrupted.
- Whether the transition must reverse.

The AI agent should reconstruct these effects using native animations and state transitions.

Do not silently omit animations or visual effects because they are difficult to implement.

If an effect cannot be reproduced efficiently, propose a visually similar alternative and explain the difference.

---

# 11. Graphics and UI Architecture

The graphics system should be built around LVGL with hardware-assisted rendering where supported.

The overall rendering pipeline should be:

Figma design and SVG assets  
→ Design tokens and asset processing  
→ C++ UI components  
→ SVG rasterization where necessary  
→ PSRAM asset cache  
→ LVGL rendering and composition  
→ PPA acceleration where supported  
→ Display framebuffer  
→ MIPI DSI display

## 11.1 Performance Targets

Target:

- 60 FPS for lightweight animations and basic interactions.
- At least 30 FPS for complex screen transitions where achievable.
- Responsive touchscreen input.
- No unnecessary blocking on asset loading.
- Stable rendering performance.
- Predictable memory consumption.

Frame time budgets:

- 60 FPS: approximately 16.67 ms.
- 30 FPS: approximately 33.33 ms.

These are goals, not guaranteed ESP32-P4 performance.

The display's refresh rate does not guarantee that the application renders at the same frame rate.

The actual performance must be profiled on physical hardware.

## 11.2 SVG Rendering

SVG graphics should be supported through ThorVG or the appropriate LVGL vector graphics implementation.

Use SVGs for:

- Icons.
- Logos.
- Illustrations.
- Scalable graphics.
- Reusable visual components.

Avoid repeatedly parsing and rasterizing static SVG files.

Preferred strategy:

1. Load the SVG source.
2. Rasterize it at the required output resolution.
3. Cache the resulting image.
4. Reuse the cached image during animation.
5. Regenerate the rasterization only when necessary.

Not every desktop-browser SVG feature is supported by embedded SVG rendering.

Avoid assuming compatibility with advanced SVG filters, arbitrary blend modes, scripts or browser-specific behavior.

An asset validation pipeline should identify unsupported SVG features before deployment.

## 11.3 Hardware Acceleration

Investigate and enable supported PPA and DMA acceleration.

Benchmark each accelerated operation against its software equivalent.

Prioritize acceleration for:

- Image composition.
- Alpha blending.
- Supported scaling.
- Supported rotation.
- Large image operations.
- Color-format conversions where applicable.

Some operations may perform better in software for small workloads due to hardware submission overhead.

Do not force every operation through hardware acceleration without profiling.

---

# 12. Visual Design Guidelines

The desired visual style is inspired by modern consumer electronics interfaces, particularly clean smartphone-like operating systems.

The UI should not look like a traditional embedded controller.

Desired visual characteristics:

- Sharp typography.
- Clean spacing.
- High-resolution icons.
- Modern rounded components.
- Smooth animation curves.
- Transparency.
- Layered surfaces.
- Subtle shadows.
- Gradient accents.
- Consistent visual hierarchy.
- Carefully implemented frosted-glass effects.

## 12.1 Recommended Effects

Use freely where appropriate:

- Solid colors.
- Rounded rectangles.
- Simple transparency.
- Transparent SVG icons.
- Position animations.
- Basic scaling.
- Simple rotation.
- Linear gradients.
- Button feedback.
- Crossfades.
- Page transitions.
- Small overlay animations.

Use with optimization:

- Radial gradients.
- Complex vector illustrations.
- Large transparent overlays.
- Drop shadows.
- Inner shadows.
- Image masks.
- Animated gradients.
- Complex SVG path animations.
- Glassmorphism.

## 12.2 Effects to Avoid or Simplify

Avoid relying on:

- Continuous full-screen Gaussian blur.
- Full-screen live background blur at 60 FPS.
- Real-time Liquid Glass refraction.
- Complex SVG filter chains.
- Multiple overlapping full-screen translucent layers.
- Hundreds of simultaneously animated particles.
- Arbitrary programmable GPU shaders.
- Unnecessary full-screen redraws.
- Repeated rasterization of static SVGs.
- Large decoded images that exceed the working-memory budget.

The P4 can create a premium interface, but the renderer must be designed around its actual capabilities.

## 12.3 Recommended Starting Design Values

These are initial guidelines rather than hardware limits:

- Card opacity: 15–85%.
- Border opacity: 10–30%.
- Corner radius: 12–32 px.
- Cached shadow blur: 8–24 px.
- Cached background blur: 12–32 px.
- Gradient stops: 2–3.
- Screen transition duration: 250–400 ms.
- Button animation duration: 100–180 ms.
- Modal animation duration: 200–300 ms.
- Start with 3–6 simultaneously animated elements.
- Prefer 1–2 overlapping translucent layers.

Adapt these values to the actual design and profiling results.

---

# 13. Optimized Blur System

I want modern-looking transparency and blur, but I understand that continuously rendering full-resolution blur may be too expensive.

Implement a cached, low-resolution blur system if required by the Figma design.

Potential algorithm:

1. Capture the relevant background or obtain its source image.
2. Downsample from 1280 × 720 to 320 × 180.
3. Apply an optimized separable blur.
4. Cache the blurred image.
5. Scale it to the required output dimensions.
6. Composite translucent cards over it.
7. Render foreground icons, text and controls sharply.
8. Recalculate only when the background changes sufficiently.

Downsampling both dimensions by four reduces the pixel count involved in the blur stage by 93.75%.

This does not include the additional scaling and compositing cost.

Potential optimizations:

- Blur only the affected region.
- Cache multiple blur levels.
- Use a lower update rate for blurred backgrounds.
- Precompute wallpaper blur.
- Use separable box or Gaussian approximations.
- Use hardware-assisted scaling where appropriate.
- Reuse temporary buffers.
- Avoid memory allocations during animation.
- Provide a lower-cost visual fallback.

The blur system should be optional and benchmarked independently.

Do not invest excessive development effort into blur before basic rendering and device functionality are stable.

---

# 14. UI Framework Architecture

Create a modular, reusable UI architecture rather than putting the entire application in a single source file.

Potential modules:

## Application

- Application initialization.
- Service coordination.
- Application lifecycle.
- Event dispatch.
- Screen management.
- Global application state.

## Graphics

- Display initialization.
- Framebuffer management.
- Graphics acceleration.
- Asset loading.
- SVG rendering.
- Image cache.
- Font management.
- Optional blur renderer.
- Graphics diagnostics.

## UI

- Reusable components.
- Layout system.
- Navigation controller.
- Screen transitions.
- Animation management.
- Theme system.
- Design tokens.
- Gesture handling.
- Accessibility considerations.

## Device Services

- Battery monitoring.
- Power management.
- Audio.
- Barcode scanner.
- Wi-Fi.
- Bluetooth.
- Storage.
- OTA.
- Device information.

## Platform

- ESP32-P4 hardware backend.
- Desktop simulation backend.
- Hardware abstraction interfaces.
- Board-specific configuration.

The UI should not depend directly on low-level peripheral drivers.

Use interfaces or event-driven communication so hardware-specific implementations can be replaced without rewriting the UI.

---

# 15. Suggested Repository Structure

    handheld/
        CMakeLists.txt
        README.md
        sdkconfig.defaults
        partitions.csv

        main/
            app_main.cpp
            application.cpp
            application.hpp

        components/
            platform/
                include/
                esp32p4/
                desktop/

            graphics/
                display/
                renderer/
                svg/
                image_cache/
                blur/
                fonts/

            ui/
                core/
                components/
                screens/
                navigation/
                animation/
                theme/
                design_tokens/

            services/
                battery/
                power/
                scanner/
                audio/
                wifi/
                bluetooth/
                storage/
                ota/

            diagnostics/
                logging/
                profiler/
                memory/
                telemetry/

        assets/
            svg/
            images/
            fonts/
            audio/
            themes/

        tools/
            asset_pipeline/
            figma_import/
            svg_validation/
            firmware_packaging/
            ota_tools/

        simulator/
            CMakeLists.txt
            src/
            mock_services/

        hardware/
            schematics/
            pinouts/
            component_datasheets/
            electrical_notes/

        mechanical/
            rev_a/
            rev_b/
            rev_c/
            rev_d/
            reference_models/

        tests/
            unit/
            integration/
            hardware/
            performance/
            visual_regression/

        docs/
            architecture/
            decisions/
            development/
            manufacturing/
            troubleshooting/

This is a suggested starting structure.

Adjust it where necessary to follow ESP-IDF component conventions and avoid overengineering the first prototype.

---

# 16. Desktop Simulator

A desktop simulator is a major requirement.

I want to develop and test the application interface on my Mac before repeatedly flashing the physical device.

Use LVGL with SDL or another appropriate desktop display/input backend.

The simulator should:

- Render at 1280 × 720.
- Support mouse-based touchscreen simulation.
- Support navigation and transitions.
- Load the same graphical assets as the embedded application.
- Use the same UI components.
- Simulate battery percentage.
- Simulate charging.
- Simulate scanner connection status.
- Allow manual injection of barcode data.
- Simulate Wi-Fi and Bluetooth states.
- Simulate OTA progress and failures.
- Play UI sounds.
- Provide graphics debugging tools.
- Provide screenshot capture.
- Support visual comparison against Figma references.

Use mock implementations of hardware services.

Example mock services:

- MockBatteryService.
- MockScannerService.
- MockWifiService.
- MockBluetoothService.
- MockAudioService.
- MockOTAService.

The simulator must not be mistaken for an accurate ESP32-P4 performance benchmark.

Desktop performance only validates functionality and visual fidelity.

Embedded hardware performance must be measured separately.

---

# 17. Threading and Application Performance

Use FreeRTOS appropriately.

Potential execution responsibilities:

- UI/rendering task.
- Scanner input processing.
- Network management.
- Audio playback.
- Storage and asset loading.
- OTA update operations.
- Battery and power monitoring.

Avoid creating unnecessary tasks for every small responsibility.

LVGL operations should be coordinated through its supported locking and task model.

Do not call LVGL APIs concurrently without appropriate synchronization.

Use:

- Thread-safe queues.
- Event groups where appropriate.
- Bounded buffers.
- Explicit ownership of shared resources.
- Nonblocking service APIs where practical.

Avoid:

- Blocking the UI during networking.
- Blocking the UI during SD reads.
- Unbounded queues.
- Excessive mutex contention.
- Busy-wait loops.
- Repeated heap allocation during animations.
- High-frequency polling where interrupts or events are appropriate.

Power efficiency is as important as raw performance.

---

# 18. Wi-Fi and Bluetooth

The device must support wireless connectivity.

## Wi-Fi

Required features:

- Discover nearby networks.
- Connect to supported networks.
- Store network credentials securely.
- Reconnect automatically.
- Display connectivity status.
- Report connection failures.
- Support HTTPS communication.
- Support OTA firmware updates.

## Bluetooth

Required features:

- Connect to supported devices.
- Support barcode scanner integration where compatible.
- Display connection status.
- Handle disconnections.
- Attempt reconnection.
- Support pairing management.
- Allow Bluetooth to be disabled when unnecessary.

Verify the supported capabilities of the ESP32-C6 coprocessor, ESP-Hosted configuration and selected firmware version.

Do not assume features are available simply because the C6 silicon supports them.

---

# 19. OTA Firmware Updates

Wireless firmware updates are a core feature.

Use ESP-IDF's OTA functionality.

Required features:

- Secure HTTPS downloads.
- Firmware version checking.
- Firmware compatibility validation.
- Progress reporting.
- Update cancellation when safe.
- Integrity verification.
- A/B application partitions where practical.
- Boot validation.
- Automatic rollback after failed updates.
- Recovery from interrupted downloads.
- Battery-level checks before beginning updates.
- Prevention of unsafe shutdown during critical update stages.

Potential update flow:

1. Check available firmware version.
2. Validate update manifest.
3. Check hardware and firmware compatibility.
4. Check battery and storage conditions.
5. Download firmware.
6. Verify authenticity and integrity.
7. Write inactive OTA partition.
8. Reboot into new firmware.
9. Run essential startup checks.
10. Confirm successful boot or trigger rollback.

Use signed firmware and secure update practices appropriate for the final threat model.

Do not disable certificate validation or other security checks to simplify implementation.

The OTA system must not accidentally erase user data or graphical assets stored on the SD card.

---

# 20. Local Data and Security

The device should support local configuration and application data.

Use NVS for small persistent settings.

Potential stored settings:

- UI brightness.
- Audio volume.
- Theme.
- Wi-Fi configuration.
- Scanner pairing configuration.
- Sleep timeout.
- Device preferences.
- Firmware configuration.

The exact product-specific data model will be defined later.

Avoid unnecessary logging of sensitive barcode contents.

Implement clear policies for:

- Data retention.
- Factory reset.
- Configuration migration.
- Corrupted storage recovery.
- Credential management.
- Device identity.
- Debug logging.

Do not invent an external server, cloud database, subscription system or authentication provider unless required by the actual application.

---

# 21. Mechanical and Industrial Design

The current preferred design is a landscape-oriented handheld device.

The visual reference is a premium dark graphite enclosure with:

- Large landscape touchscreen on the left.
- Separate barcode scanner enclosure on the right.
- Smooth rounded exterior corners.
- Nearly flush display glass.
- Recessed optical scanner window.
- Top-edge power button above the scanner area.
- Left-edge USB-C connector.
- Lanyard loop beside or below the USB-C connector.
- Subtle seams.
- Comfortable handheld dimensions.
- Minimal unnecessary exterior openings.

The design should resemble a professionally manufactured portable electronic terminal.

## 21.1 Enclosure Components

The enclosure should include:

- Main front housing.
- Removable rear housing.
- Internal PCB mounting features.
- Display retention features.
- Battery compartment.
- Battery protection and insulation.
- Dedicated barcode scanner compartment.
- Removable scanner window insert.
- Customizable blank scanner insert.
- Speaker mounting area.
- Speaker grille.
- Power-button mounting bore.
- USB-C mounting provision.
- Internal cable channels.
- Lanyard attachment.
- Fastener mounting points.
- Thermal management provisions.

## 21.2 Preferred Scanner Compartment

The scanner should be enclosed by the housing.

The entire factory pistol-grip scanner should not protrude from the compact final device.

The scanner optical assembly should sit behind a dedicated front opening.

The scanner's field of view must remain unobstructed.

The optical window must not cause unacceptable reflections or interfere with illumination.

Maintain appropriate optical separation if the original scan engine requires it.

Use the original optical window where practical.

The scanner panel should be removable independently from the main front enclosure to simplify mechanical revisions.

## 21.3 Lanyard

The lanyard attachment should be integrated into the left edge near the USB-C connector.

The existing Rev D design includes two approximately 4 mm openings and an internal reinforced bridge.

The anchor should:

- Support a wrist strap.
- Be comfortable to handle.
- Avoid sharp edges.
- Keep the cord away from the USB-C connector.
- Be structurally reinforced.
- Avoid transferring load to the PCB or battery.

The lanyard anchor must be physically strength-tested before relying on it to prevent drops.

## 21.4 Battery Safety and Mechanical Clearances

The battery must never be compressed by the enclosure.

Allow appropriate clearance for manufacturing tolerances and battery thickness changes.

Keep the battery away from:

- Sharp screws.
- Sharp internal edges.
- Exposed solder joints.
- Excessive heat sources.
- Unprotected conductive components.

Use suitable insulation and non-damaging retention methods.

Do not treat the battery as a structural component.

## 21.5 Thermal Management

Although the ESP32-P4 is more power efficient than a Linux SBC, heat still matters.

Investigate:

- Processor temperature under sustained rendering.
- Wireless coprocessor temperature.
- Display driver temperature.
- Battery charging temperature.
- Audio amplifier temperature.
- Combined operation while charging.

Prevent excessive heat transfer into the battery.

Do not add unnecessary ventilation holes before testing.

The final enclosure should balance heat dissipation, durability and dust resistance.

---

# 22. Manufacturing Materials

## Preferred Final Material

**Multi Jet Fusion PA12 nylon**

Desired finish:

- Matte black.
- Dark graphite.
- Bead blasted, dyed or appropriately vapor smoothed.

Reasons:

- Lightweight.
- Durable.
- Good impact resistance.
- Complex geometry support.
- More professional surface finish than typical FDM prints.

## Prototype Material

**PETG**

Use PETG for inexpensive mechanical fit-check prints.

Potential settings:

- 0.4 mm nozzle.
- 0.16–0.20 mm layer height.
- At least three wall loops.
- Appropriate infill for structural features.

Print orientation and supports should be determined from the actual model.

## Alternative Materials

- ASA for heat resistance and outdoor durability.
- ABS for general durable housing applications.
- Polycarbonate for applications requiring greater impact resistance, subject to manufacturing difficulty.

Avoid a completely metal housing initially because it may interfere with Wi-Fi and Bluetooth antenna performance.

Preferred fasteners:

- Black stainless steel M2 screws.
- Brass threaded inserts or an appropriate equivalent for the manufacturing process.

All wall thicknesses, tolerances and fastening methods must be reviewed against the selected manufacturing process.

---

# 23. Existing CAD Files

The following CAD packages were generated during earlier design iterations.

## Rev A

IoT_Handheld_FreeCAD_RevA.zip

Original ESP32-S3 and 4-inch display enclosure.

## Rev B

IoT_Handheld_FreeCAD_RevB.zip

Slimmer ESP32-S3 enclosure with FPC breakout.

## Rev C

IoT_Handheld_RevC.zip

Integrated 5-inch ESP32-P4 touchscreen enclosure.

## Rev D

IoT_Handheld_RevD_NETUM.zip

Current barcode scanner enclosure package.

Rev D includes two configurations:

    Compact_transplant/
        Assembly.step
        Front_frame.stl
        Rear_shell.stl
        Scanner_window_insert.stl
        Scanner_blank_insert.stl
        validation.json

    Intact_scanner/
        Assembly.step
        Front_frame.stl
        Rear_shell.stl
        Scanner_window_insert.stl
        Scanner_blank_insert.stl
        validation.json

    Open_in_FreeCAD.FCMacro
    build.py
    README.txt
    CAD_preview.png

The geometry was generated using CadQuery and Open Cascade.

The previous modeling environment did not have FreeCAD installed.

Consequently:

- The FreeCAD macro was not execution-tested.
- The imported STEP geometry does not necessarily contain native FreeCAD constraint-driven sketch history.
- Electronics were modeled using reference envelopes.
- Collision checks were performed against modeled envelopes, not physical hardware.
- Actual scanner fit has not been validated.
- Actual USB-C and button alignment has not been validated.

These files are a starting point and should be inspected before modification.

Do not regenerate the entire mechanical design without reviewing the existing source and model files.

The CAD files must be supplied separately to the T3 Code workspace. Their filenames being mentioned in this document does not mean that they are already available locally.

---

# 24. Hardware Shopping List and Budget

The previous electronics target was under $100, excluding the scanner already selected, enclosure manufacturing, tools and supplies already owned.

## Main hardware

Waveshare ESP32-P4-WIFI6-Touch-LCD-5

Estimated target price: $53.17

https://www.amazon.com/s?k=Waveshare+ESP32-P4-WIFI6-Touch-LCD-5

## Battery

Protected 3.7 V 2500 mAh LiPo battery

Estimated price: $14.95

https://www.amazon.com/s?k=protected+3.7V+2500mAh+LiPo+battery

## Battery fuel gauge

MAX17048 module

Estimated price: $9.99

https://www.amazon.com/s?k=MAX17048+battery+fuel+gauge+module

## Battery connector or adapter

Estimated price: $4.99

https://www.amazon.com/s?k=MX1.25+2+pin+battery+connector

Verify the exact connector family, pitch and polarity before ordering.

## Storage

Existing 128 MB microSD card.

Cost: $0.

Only purchase a replacement if necessary.

## Speaker

Use included speaker if available.

Estimated additional cost: $0.

## Previous electronics subtotal

Approximately $83.10 before taxes and shipping.

## Additional Rev D hardware

The barcode scanner revision may require additional items:

- Mechanically latching push button.
- Appropriate power-control circuitry.
- Panel-mounted USB-C extension.
- Scanner retention components.
- Internal wiring.
- Electrical insulation.
- Screws and threaded inserts.
- Wrist strap.
- Potential additional battery charging arrangements.

The original under-$100 budget has not been revalidated after these additions.

Amazon prices were not directly verified in earlier discussions. Some prices were retailer reference prices or estimates.

Do not claim the final device costs under $100 without validating the complete current bill of materials.

---

# 25. Hardware That Is No Longer Required

Do not include the following superseded components unless a new engineering decision explicitly requires them:

- ESP32-S3 Feather.
- FeatherS3[D].
- Original 4-inch Hosyond SPI touchscreen.
- 14-pin SPI display FPC breakout.
- Separate SPI display wiring.
- Dedicated wake button.
- Large 16 GB or 128 GB microSD card.
- Raspberry Pi Compute Module.
- Raspberry Pi carrier board.
- Radxa development board.
- Separate Linux power-management system.
- Rive runtime.

The current project uses the integrated ESP32-P4 display architecture.

---

# 26. Diagnostics and Profiling

Implement useful development diagnostics from the beginning.

Potential measurements:

- UI frame rate.
- Average frame time.
- Worst-case frame time.
- Render time.
- Touch input latency.
- PPA utilization where measurable.
- Internal SRAM usage.
- PSRAM usage.
- Largest available memory block.
- Asset cache size.
- Asset cache hit rate.
- Image decoding time.
- SVG rasterization time.
- SD read latency.
- Audio underruns.
- CPU utilization.
- Wi-Fi connectivity.
- Scanner connection stability.
- Battery voltage.
- Estimated battery percentage.
- Charging state.
- System temperature where measurable.

A debug overlay may be included in development builds.

The diagnostics system should be removable or disabled in production builds.

Avoid introducing significant profiling overhead into the rendering loop.

## Required Graphics Benchmarks

Create individual benchmark screens for:

1. Basic static UI.
2. Scrolling lists.
3. SVG rasterization.
4. Cached SVG composition.
5. Transparent cards.
6. Full-screen fades.
7. Animated scaling.
8. Animated rotation.
9. Screen transitions.
10. Cached shadows.
11. Low-resolution blur.
12. Image decoding.
13. Concurrent graphics and audio.
14. Concurrent graphics and barcode scanning.
15. Concurrent graphics and Wi-Fi activity.

Use measured results to establish the actual design limits of the device.

---

# 27. Testing Requirements

## Hardware Bring-Up

Verify independently:

- Display initialization.
- Correct landscape orientation.
- Touchscreen coordinates.
- PSRAM initialization.
- Flash size.
- MicroSD compatibility.
- Audio playback.
- Battery charging.
- Battery monitoring.
- Wi-Fi connectivity.
- Bluetooth connectivity.
- Barcode scanner communication.
- USB functionality.
- Power-button behavior.

## Software

Test:

- UI navigation.
- Animation completion.
- Rapid repeated interactions.
- Missing assets.
- Corrupted assets.
- Low-memory conditions.
- SD card removal and failure.
- Network interruptions.
- Scanner disconnects.
- Scanner reconnection.
- Duplicate scan handling.
- Audio playback failures.
- Configuration persistence.
- Interrupted OTA updates.
- Firmware rollback.
- Low-battery behavior.
- Factory reset.

## Mechanical

Verify:

- Screen fit.
- PCB mounting.
- Battery clearance.
- Scanner optical alignment.
- Scanner field of view.
- USB-C alignment.
- USB-C cable insertion clearance.
- Button fit and movement.
- Screw retention.
- Lanyard strength.
- Speaker placement.
- Wi-Fi and Bluetooth performance inside the enclosure.
- Temperature during sustained operation.
- Comfort during handheld usage.

Do not claim production readiness until these have been tested.

---

# 28. Development Roadmap

## Phase 0 — Requirements and Verification

- Inspect the exact hardware documentation.
- Confirm the Waveshare board revision.
- Confirm silicon revision and memory configuration.
- Establish a verified bill of materials.
- Identify available peripheral pins.
- Verify scanner protocols.
- Verify power-management circuitry.
- Identify missing electrical components.
- Inspect existing CAD packages.

Deliverable:

Verified technical requirements and unresolved-risk register.

## Phase 1 — Hardware Bring-Up

- Create an ESP-IDF project.
- Integrate the manufacturer's BSP.
- Initialize the display.
- Initialize touch input.
- Configure landscape mode.
- Verify memory.
- Test microSD.
- Test audio.
- Test Wi-Fi and Bluetooth.

Deliverable:

Stable hardware diagnostic firmware.

## Phase 2 — Desktop Simulator and UI Foundation

- Establish SDL simulator.
- Implement hardware abstraction interfaces.
- Implement mock services.
- Establish reusable UI components.
- Create theme and design-token systems.
- Implement navigation.
- Establish animation architecture.

Deliverable:

Functional desktop application foundation.

## Phase 3 — Asset and Rendering Pipeline

- Implement SVG loading.
- Implement image loading.
- Implement asset caching.
- Configure hardware acceleration.
- Implement font handling.
- Establish graphics memory budgets.
- Build graphics benchmark screens.

Deliverable:

Measured rendering capabilities and optimized asset system.

## Phase 4 — Figma Implementation

- Inspect actual Figma design.
- Extract design tokens.
- Extract icons and graphical assets.
- Implement reusable components.
- Implement application screens.
- Implement transitions.
- Compare against Figma reference screenshots.
- Optimize unsupported or expensive effects.

Deliverable:

Visually accurate interactive application.

## Phase 5 — Scanner Integration

- Verify scanner communication protocol.
- Implement supported scanner transport.
- Implement barcode input service.
- Implement pairing and reconnection.
- Implement scan feedback.
- Connect scanner events to application logic.

Deliverable:

Reliable barcode scanning functionality.

## Phase 6 — Battery, Power and OTA

- Integrate battery monitoring.
- Implement battery UI.
- Implement brightness and sleep management.
- Engineer physical latching power control.
- Implement safe shutdown.
- Implement secure OTA updates.
- Verify rollback and recovery.

Deliverable:

Portable, rechargeable and maintainable device firmware.

## Phase 7 — Mechanical Integration

- Measure all purchased components.
- Inspect NETUM internal assemblies.
- Update scanner mounting geometry.
- Verify USB-C placement.
- Verify latching button dimensions.
- Refine battery clearances.
- Optimize enclosure thickness.
- Print inexpensive prototype.
- Test physical assembly.

Deliverable:

Functional assembled handheld prototype.

## Phase 8 — Optimization and Final Manufacturing

- Profile real hardware.
- Optimize bottlenecks.
- Perform battery runtime measurements.
- Perform thermal testing.
- Test durability.
- Refine final enclosure.
- Manufacture premium PA12 housing when ready.

Deliverable:

Polished and validated device prototype.

---

# 29. Instructions for T3 Code and AI Agents

Act as a coordinated embedded systems engineering team rather than a generic application code generator.

Use specialized agents where beneficial.

Suggested agent responsibilities:

## Lead Architect

- Own overall architecture.
- Define interfaces.
- Coordinate subsystem development.
- Review dependencies.
- Prevent contradictory architectural decisions.
- Maintain architecture documentation.

## Embedded Systems Engineer

- ESP-IDF integration.
- Board support package.
- Drivers.
- FreeRTOS.
- Hardware communication.
- Memory management.

## Graphics Engineer

- LVGL integration.
- PPA acceleration.
- SVG rendering.
- Graphics caching.
- Animation performance.
- Optional blur implementation.
- Rendering benchmarks.

## UI Implementation Engineer

- Figma inspection.
- Design-token extraction.
- Reusable components.
- Screen implementation.
- Interaction fidelity.
- Animation reconstruction.
- Visual regression testing.

## Device Integration Engineer

- Scanner protocols.
- Bluetooth.
- Wi-Fi.
- Audio.
- Storage.
- Battery monitoring.

## Electrical and Power Engineer

- Battery compatibility.
- Charging.
- Latching power-button integration.
- Safe shutdown.
- Electrical validation.
- Power consumption.

## Mechanical Engineer

- FreeCAD/CadQuery inspection.
- Component measurements.
- Enclosure modifications.
- Scanner mounting.
- USB-C fit.
- Lanyard reinforcement.
- Manufacturing tolerances.

## QA and Performance Engineer

- Unit tests.
- Integration tests.
- Hardware validation.
- Profiling.
- Failure recovery.
- Build verification.
- Documentation of limitations.

Agents should coordinate through shared specifications, interfaces and architecture decision records.

Do not allow multiple agents to independently redesign the same subsystem.

Use separate branches or controlled work areas where appropriate.

Review changes before integration.

---

# 30. Development Rules

1. Verify hardware documentation before writing board-specific code.

2. Do not invent GPIO mappings, peripheral addresses, driver APIs or board capabilities.

3. Use manufacturer examples to establish working hardware initialization.

4. Keep the code modular but avoid excessive premature abstraction.

5. Prefer working incremental milestones over large untested code-generation passes.

6. Compile and test regularly.

7. Maintain the desktop simulator alongside embedded firmware.

8. Preserve visual fidelity to Figma.

9. Explain any visual deviations.

10. Optimize based on profiling rather than speculation.

11. Do not redesign the entire codebase whenever a subsystem changes.

12. Maintain clear documentation and architecture decision records.

13. Separate verified facts from assumptions.

14. Do not silently change selected hardware.

15. Do not make unsupported performance or battery-life claims.

16. Do not introduce unnecessary cloud services.

17. Handle hardware and software errors gracefully.

18. Keep security and power safety requirements intact.

19. Require physical measurements before final manufacturing.

20. Do not perform purchases, destructive file operations or hardware modifications without authorization.

---

# 31. Major Unresolved Engineering Questions

The following items require resolution before the device can be considered fully engineered.

## Scanner

- What are the actual dimensions of the NETUM optical assembly?
- What are the dimensions of its processing PCB?
- Can the original electronics be transplanted safely?
- Can its original optical window be reused?
- Does the exact scanner support BLE HID or another compatible BLE protocol?
- Can the onboard ESP32-C6 expose the required Bluetooth functionality?
- Would USB HID be more reliable?
- Can the scanner support automatic scanning without an external trigger?
- Should the scanner retain its own battery?

## Power

- What power-control circuit does the exact Waveshare board use?
- How should the mechanical latching button interface with it?
- Can charging remain active while the system is off?
- What is the actual device peak current?
- Is the selected LiPo rated for that load?
- Is a separate MAX17048 actually necessary?
- What is the exact battery connector and polarity?

## Graphics

- What is the actual LVGL frame rate at 1280 × 720?
- Which PPA operations are supported by the selected software versions?
- How expensive is SVG rasterization?
- What is the optimal framebuffer configuration?
- How much PSRAM remains during realistic operation?
- Can cached blur meet the desired visual quality?
- What UI effects require alternative implementations?

## Mechanical

- What is the exact display/PCB assembly thickness?
- What are the exact USB-C connector coordinates?
- What are the exact power-button dimensions?
- Can the compact scanner envelope be reduced?
- What is the minimum safe battery clearance?
- What is the optimal final enclosure thickness?
- Can the device remain comfortable during prolonged handheld use?
- Is the lanyard anchor strong enough?

## Application

- What are the exact product-specific workflows?
- What should happen after scanning a barcode?
- What local or remote data sources will be used?
- What screens and interactions will be included?
- What data needs persistent storage?

Do not resolve the product-specific application questions by inventing requirements.

---

# 32. Current Target Product Specification

**Processor:** ESP32-P4.

**Wireless processor:** ESP32-C6.

**Display:** 5-inch IPS capacitive touchscreen.

**Resolution:** 1280 × 720 landscape.

**RAM:** 32 MB PSRAM, subject to board verification.

**Flash:** 32 MB, subject to board verification.

**External storage:** Existing 128 MB microSD initially; 2 GB if necessary.

**Graphics:** LVGL, SVG, ThorVG, hardware-assisted composition and cached raster graphics.

**Visual effects:** Transparency, smooth transitions, gradients, cached shadows and optimized blur.

**Audio:** Startup chime, scan feedback and short sound effects.

**Scanner:** NETUM NT-1228BC, subject to compact integration feasibility.

**Battery:** Protected 2500 mAh single-cell LiPo.

**Battery monitoring:** MAX17048 or verified equivalent.

**Charging:** USB-C.

**Power control:** Premium mechanical latching push button, electrical implementation pending.

**Connectivity:** Wi-Fi 6 and BLE through supported board firmware.

**Firmware updates:** Secure OTA with rollback.

**Enclosure:** Custom landscape handheld design.

**Current compact CAD dimensions:** 202 × 88 × 34 mm.

**Final dimensions:** To be optimized after physical measurements.

**Material:** MJF PA12 nylon.

**Prototype material:** PETG.

**Lanyard:** Reinforced integrated wrist-strap anchor beside USB-C.

**Development:** ESP-IDF, C++, FreeRTOS, LVGL, Figma and AI-assisted implementation.

---

# 33. Immediate Instructions

Begin by inspecting the current repository and any hardware documentation, Figma files, CAD files or other project assets that I provide.

If the repository is empty, establish the initial project structure without prematurely implementing the entire product.

First, produce:

1. A verified hardware compatibility report.
2. A list of confirmed and unconfirmed specifications.
3. A subsystem architecture.
4. A dependency and software-version compatibility matrix.
5. A hardware bring-up plan.
6. An incremental implementation roadmap.
7. A proposed desktop simulator architecture.
8. A risk register.
9. A list of missing component measurements.
10. A clear list of decisions that require my input.

Then begin implementing the foundational software and diagnostic functionality.

Prioritize getting the display, touch, graphics acceleration, memory, storage and simulator working before implementing advanced effects.

Treat the scanner transplant and mechanically latching power-control circuitry as unresolved engineering tasks.

The objective is to build a genuinely functional, optimized, premium-looking handheld device—not merely generate code that appears complete.

Work incrementally, preserve existing progress, compile frequently, validate each milestone and keep the project maintainable.

**End of project context.**