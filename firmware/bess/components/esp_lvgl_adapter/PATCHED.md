# esp_lvgl_adapter 0.6.4, patched for Rev D

A copy of `espressif/esp_lvgl_adapter` 0.6.4 (Apache-2.0, see LICENSE). Being in the
project's `components/` folder, it replaces the registry one the BSP asks for. Changes, all
marked "Rev D patch":

- `esp_lv_adapter_set_rotation()`: change the rotation at runtime (portrait/landscape).
  Partial tear modes on a display registered rotated only; the bridge switches angle,
  forgets the frame-diff history and LVGL's resolution is swapped.
- The flush picks the rotate pipeline from the *configured* rotation, so rotating back
  to 0 at runtime keeps the PPA path and its buffers.
- PPA copy at 0 degrees: the destination offset was left at (0, 0); now the area's own.

To update the adapter: copy the new release here and reapply these changes.
