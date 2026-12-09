> **Note:** The Nov 2026 PlatformIO / `src/Cloud.cpp` / `include/power_platform.local.h` entries below were run on the retired ESP32-S3 station (now archived on branch `legacy/esp32-s3`, tag `s3-final`). The active ESP32-P4 firmware uses `firmware/bess/main/Cloud.cpp` and `app/config/secrets.local.h`.

# Local verification — 2026-11-12

## Passed

- `node power-platform/tools/build.mjs`: generated the self-contained Office Script and the migrated full dashboard fragment.
- `node --test power-platform/tests/*.test.mjs`: **14 tests passed**. Covers viewer/editor/station isolation, workbook/device/dashboard round trips, leading-zero barcodes, retry deduplication, conflict rejection, bulk partial success, category/year operations, photo validation, bounded telemetry receipts, portal flow routing, ambiguous-request retries, RPC coverage, generated JavaScript syntax, interrupted workbook projection recovery, journal failure, and non-destructive setup.
- `node power-platform/tools/typecheck.mjs '/Applications/Visual Studio Code.app/Contents/Resources/app/extensions/node_modules/typescript/lib/typescript.js'`: strict TypeScript passed against the local declaration of the Excel API surface used by the script.
- Installed `xtensa-esp32s3-elf-g++` 8.4.0: `-fsyntax-only -std=gnu++17` on `src/Cloud.cpp` with the project's PlatformIO-generated include paths/defines, first with `STATION_POWER_PLATFORM=0`, then with `=1` and synthetic nonsecret configuration. **Both passed.** `tools/check-firmware-transport.py` reproduces this check when `.vscode/c_cpp_properties.json` is present.
- Tracked migration changes pass `git diff --check`. Scanning new Power Platform files for the existing Google tokens found no copies.

## Not completed / not claimed

- Full PlatformIO compile/link: see "Live tenant setup" below. The earlier stalls were caused by evicted (iCloud `dataless`) files in the `.pio` cache, not by the code.
- Office Scripts tenant editor/runtime: no Microsoft resources exist yet. The local fake does not reproduce connector consistency, quotas or the actual Office compiler.
- Live flow permissions, persistent guard behavior, response shapes, certificate chain and Power Pages layout: require constructing the flows/site and running SETUP.md acceptance tests.
- Physical ESP32 connectivity, reboot/offline behavior and scans: no station was flashed or contacted.

The flow JSON files are assembly specifications and schemas, not an exported Power Platform solution. The deployment is pending tenant creation/configuration. Google source files and the user's pre-existing changes were preserved.

# Local verification — 2026-11-13 (engine parity pass)

Commands run from `power-platform/`:

- `node tools/build.mjs`: regenerated `StationWorkbook.ts` and the dashboard template.
- `node --test tests/*.test.mjs`: **22 tests passed, 0 failed.** Added since the 14 above: wire shapes for snapshot/event/metrics/dashboard/admin data compared field by field with the Google scripts; scans for unknown and archived items; bad device clock; station project endpoint; no-op saves and restores; restore-duplicate refusal; category cleanup; audit details; bounded scan receipts; changed-tables-only workbook writes; a hand-typed Excel row through reconcile to the station snapshot; and `tests/flows.test.mjs`, which checks the workflow-definition skeletons (single Excel caller, concurrency 1, no retry, guard released only on success, literal roles, token stripped, 403/503/200 responses, no 202) and runs every example payload through the engine.
- `node tools/typecheck.mjs <VS Code bundled typescript.js>`: strict check passed against the local Excel declaration. No `any`, no network calls in the script.

Still not verified, in addition to the list above: the workflow-definition skeletons were written by hand and have not been compared with Peek code in a tenant; how real Excel stores apostrophe-prefixed text in Text-formatted cells (SETUP.md step 7 has a live check); script run time on a workbook near the 1.2 million character bound. Firmware was not rebuilt in this pass. Any StationWorkbook script already saved in Excel predates this build and must be replaced.

# Live tenant setup — 2026-11-17

Done in the school tenant (environment "Alcovy High School Student's Environment"), through the signed-in browser and the Dataverse Web API:

- Office Script in `Equipment Station.xlsx` replaced with the regenerated `StationWorkbook.ts` (437 lines); executor `getDashboard` returned the new response shape.
- Flows in solution **Equipment Station**: Station Workbook Executor (child flow, both connections now "Use this connection" so it can be a child), Station Viewer and Station Editor (Power Pages trigger, literal roles `viewer` / `editor`, Run a Child Flow, `result` output), Station Device (HTTP trigger, Anyone, secure Compose token check, 403/503/200 responses). All On.
- Station Viewer run from Power Automate with `{"method":"getDashboard","args":[]}`: Succeeded (38 s).
- Station Device endpoint (curl): wrong token -> HTTP 403 `{"ok":false,"error":"forbidden"}`; correct token snapshot -> HTTP 200 with the snapshot JSON in 18 s.
- Power Pages site "AVTF Dashboard Site": web roles Equipment Viewers / Equipment Editors, web templates Station Configuration and Equipment Dashboard, page template, page `/equipment` with a restrict-read access rule for both roles, site settings `Station/ViewerFlowId`, `Station/EditorFlowId`, `Station/WorkbookUrl`, flows registered (Viewer: both roles, Editor: Equipment Editors only), the signed-in maker's contact holds Equipment Editors.
- Firmware: **`pio run -e station` builds and links** (2026-11-18, 111 s, RAM 17.1 %, flash 26.1 %, `.pio/build/station/firmware.bin`). Earlier stalls were scons blocking forever on `.pio/libdeps` files that macOS had evicted to iCloud (`ls -lO` shows `dataless`, and `head` on them never returns). Fix: `rm -rf .pio` and rebuild. If `pio` ever hangs at "Scanning dependencies", check `ls -lRO .pio | grep -c dataless`. Not flashed: the station was not on USB. Flash with `pio run -e station -t upload`.
- Data: the Google sheet ("AVTF Equipment check-in") was imported with a one-time Office Script: 122 items (7 archived), 79 students in 6 classes, 6 log rows, 159 change rows, 45 metrics rows. Photos were not migrated (they are Drive file IDs). The Device endpoint's `snapshot` for station `F8C3DBA172E0` returns 115 active items and 6 classes.
- Station security: the Device flow accepts only token + device allowlist (`F8C3DBA172E0`, comma-separated list in the `Token_ok` Compose). Tested over HTTPS: right token + right device 200; old token 403; right token + unknown device 403; garbage token 403. The token was rotated on 2026-11-18 and lives only in git-ignored `include/power_platform.local.h` and `~/.station-secrets/`.
- Station firmware: `include/power_platform.local.h` (git-ignored) holds the signed URL, a new 48-hex device token and the DigiCert Global Root G2 PEM, which validates the endpoint's chain. Token and URL are kept in `~/.station-secrets/` (mode 600).

Not done / blocked:

- **Portal sign-in**: `https://avtfdashboard.powerappsportals.com` redirects to Microsoft sign-in and stops at "Need admin approval" (app "Portals-AVTF Dashboard Site", client id 3fcd09a9-adb3-41b2-97f0-1330bb7bc421). A school tenant administrator must grant consent. Until then the dashboard page, role isolation and the browser-to-flow path are untested.
- Firmware image not built or flashed (see below); no station was on USB.
- Google data was not migrated: the equipment spreadsheet is not in the connected Drive.

## Web hosting without Power Pages (2026-11-18)
Verified live against the real flows and workbook:
- `GET` on the *Station Web* URL: 200, `text/html`, 233 KB, `Referrer-Policy: no-referrer`, API URL embedded.
- *Station Web API*: wrong code 403; empty code 403; viewer `getDashboard` 200 (115 items); viewer `getAdminData` refused (`forbidden`); editor `getAdminData` 200 (122 items, 79 students, 6 classes). 16 to 35 s per call.
- Browser: the code screen appears; viewer code shows the dashboard "View only", with the imported scan history; editor code shows "Editor" and the Equipment view (115 items, 7 archived, categories).
- Bug found and fixed by this test: `getAdminData` used `[...new Set(...)]`, which Excel's script runtime rejects (`Invalid array length`) and which left the executor guard `Busy`. Fixed in `engine.ts`, covered by `tests/web.test.mjs`, script redeployed, guard reset.
- Not tested live: editor writes from the web page (saveRecord and friends); they use the same executor path as the station's verified scan writes and are covered by the engine tests.
