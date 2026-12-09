[← Back to AVTF B.E.S.T. Root](../README.md)

# Equipment Station: Power Automate + Excel + Web Dashboard

> [!NOTE]
> **Current hosting model:** The dashboard is served directly by Power Automate flows with viewer/editor access codes rather than Power Pages (see [`WEB-HOSTING.md`](WEB-HOSTING.md)). The Power Pages templates remain in `power-pages/` for reference.


This folder contains the Microsoft migration of the existing Google dashboard and backend. The Google files remain available for rollback. The Microsoft version is **implemented locally, not deployed to a tenant**. Start with [SETUP.md](SETUP.md) to create the Microsoft resources, connect them, and perform acceptance testing before cutover.

## Files to use

- `office-scripts/StationWorkbook.ts`: generated, self-contained Office Script. Paste this entire file into Excel's Automate editor. `engine.ts` and `workbook.ts` are its editable sources.
- `power-pages/Dashboard.webtemplate.html`: generated migration of the full existing dashboard UI.
- `power-pages/Station-Configuration.webtemplate.html`: Power Pages Liquid configuration (web template name **Station Configuration**).
- `power-pages/station-platform.js`: portal RPC adapter. It is inlined into the generated dashboard template (Dataverse blocks `.js` Web Files), so nothing is uploaded separately.
- `power-automate/workflow-definitions.json`: workflow-definition JSON skeletons for all four flows (triggers, actions, run-after, expressions) with `<PLACEHOLDER>` values for tenant IDs. Compare against **Peek code** while building.
- `power-automate/flows.json`: the same wiring as a readable assembly blueprint. This is **not** an importable solution ZIP. Flow IDs, connections, and site registrations must be created in your environment.
- `power-automate/request.schema.json`: HTTP trigger schema for the station ingress.
- `power-automate/examples.json`: setup, reconciliation, dashboard and device payload examples.
- `../app/config/secrets.example.h`: station configuration template (`POWER_AUTOMATE_URL` and `POWER_AUTOMATE_DEVICE_TOKEN`). The real `secrets.local.h` file is git-ignored.
- `PLAN.md`: architecture, scope and acceptance criteria.

## Connection model

```mermaid
flowchart LR
  WEB["Web Dashboard (Browser)"] --> API["Station Web API Flow (Access Code -> viewer/editor)"]
  DEV["ESP32-P4 Terminal"] --> ING["Station Device Flow (Token + Device ID)"]
  API --> EXEC["Shared Station Workbook Executor (Concurrency: 1 + SharePoint Guard)"]
  ING --> EXEC
  EXEC --> SCRIPT["Excel Office Script (StationWorkbook.ts)"]
  SCRIPT --> XLS["Excel Workbook (Items, Roster, Projects, Log, Metrics)"]
```

The executor is the only connector writer and has trigger concurrency **1**. An owner-only SharePoint guard item stays Busy after a timeout/failure, blocking subsequent Excel calls until the prior script is confirmed stopped. The entry flows assign trusted roles. Browser parameters cannot promote a viewer or station to editor. Power Pages web roles protect the viewer and editor endpoints independently. The device token and signed trigger URL never appear in the webpage.

The workbook contains ordinary visible tables for Items, Roster, Projects, Log, Metrics, Categories, Changes and ArchiveLog. Hidden `_System` and `_Journal` sheets hold sequencing, retry receipts, chunked photos, and write recovery. Do not change those sheets. Manual workbook edits require pausing cloud writers, reconciliation, then resuming them.

## Functional coverage

| Existing function | Microsoft migration |
| --- | --- |
| Live dashboard, equipment status and recent activity | Preserved; five-minute automatic refresh while visible, manual refresh available |
| Equipment, students, projects, categories | Preserved, including bulk saves, CSV import UI, archive/restore and barcode labels |
| Leading-zero barcodes and optimistic edit conflicts | Preserved using text cells and persisted revisions |
| New-year actions and archived log | Preserved; archived rows stay in ArchiveLog |
| Dashboard photos | Preserved in chunks of at most 30,000 characters; JPEG validation, 48 KB/image |
| Station snapshots, check-in/out, project endpoint and telemetry | Microsoft POST transport and server handlers implemented. Same reply shapes. As before, a scan is always recorded (unknown barcodes become "Unknown item", archived items are still logged) and does not raise `dataVer`; dashboard edits and check-ins do |
| Rejection messages, no-op saves, restore-duplicate checks, category cleanup, audit details | Follow the Google station script (see `tests/engine.test.mjs`). Known differences: a batch over 20 items or 200 archive keys is refused instead of silently truncated; a scanned barcode over 80 characters is refused; photo hashes are record-revision IDs, not MD5 |
| Direct workbook changes returning to dashboard/station | Supported through the documented pause/edit/reconcile process |
| Retry after lost response | Stable request IDs; persisted receipts and replayable workbook journal |
| Google identity and editor list | Replaced by Microsoft sign-in, page permissions and separate web-role-protected flows |
| Drive folder auto-linking | Replaced by dashboard photo upload; Drive URLs do not migrate automatically |
| Firmware upload/PIN/OTA rollout | Explicitly unavailable. Firmware currently deploys over USB (dual OTA partition slots are reserved in `firmware/bess/partitions.csv`) |
| Remote photo downloading on ESP32 | Endpoint/metadata provided; current firmware has no downloader. Existing local device photos remain |

The audit uses the trusted flow identity (`Power Pages editor`), not a user-submitted email. It does not claim individual-user attribution. Add a verified server-side contact lookup if your deployment needs individual audit trails.

## Limits that affect operation

This is a small-workbook solution. Microsoft limits Run script to 1,600 calls per connection user per day and three calls per ten seconds. The shared executor delays four seconds before each call; all clients still share the daily budget. One continuously connected station uses about 576 scheduled calls/day before events; one continuously open dashboard adds 288 reads/day, plus editing and photos. Use a dedicated connection account and measure total flow usage. Multiple busy stations or large audiences should use a Dataverse/cached backend instead of direct Excel polling.

The application rejects writes when its serialized non-photo state exceeds **1.2 million characters** (the workbook has journal duplication). A full workbook answers the station with HTTP 503 so scans stay queued instead of being dropped; an administrator must archive data before they can land. This conservative bound keeps each chunked write and response below Office API limits, including ordinary Unicode. Photos have a separate limit of 3,500,000 base64 characters in the hidden `_Photos` worksheet. On first use the script migrates legacy photos, including any in a pending journal. New receipts store request digests. Logs, archives, audit rows and receipts consume space; moving Log to ArchiveLog alone does not free it. Export old logs/audit data to a separate archived workbook during maintenance. Telemetry retains the last 1,440 samples. Retry receipts are bounded per kind: the latest 288 telemetry, 1,000 scan/project and 300 editor receipts. The station holds at most 200 unsent scans in RAM, so 1,000 scan receipts outlast any retry it can make; a telemetry retry older than about a day can repeat one sample.

The workbook is a values-only application store: table styles/formulas are not a supported extension point. A write recreates only the managed tables whose rows changed (all of them when recovering an interrupted write). Unknown user columns with data are retained, but formulas are read as values and table objects are recreated.

Excel is eventually visible to the webapp: changes appear on refresh. No ten-second realtime promise is made. Office Scripts have a 120-second synchronous timeout; this station waits up to 60 seconds and safely retries unconfirmed events with the same ID. The device's existing queue is RAM-only and capped at 200 events; power loss/overflow can still lose pending scans. This migration does not claim durable offline storage on the device.

## Local verification

See [VERIFICATION.md](VERIFICATION.md) for actual results and unverified deployment checks.

Requires Node 22.18+ (native TypeScript stripping); no npm dependencies.

```sh
node power-platform/tools/build.mjs
node --test power-platform/tests/*.test.mjs
```

Optional strict TypeScript check using an already installed TypeScript module:

```sh
node power-platform/tools/typecheck.mjs /absolute/path/to/typescript/lib/typescript.js
```

The local Excel API declaration and fake validate our usage and recovery logic; they do not emulate Microsoft connector service behavior. The Office editor, flow registrations, actual permissions, workbook timing, certificate chain, and physical station must pass the live checks in SETUP.md.

## Official references

- [Power Pages cloud-flow integration](https://learn.microsoft.com/en-us/power-pages/configure/cloud-flow-integration): native endpoint, CSRF, solution-aware flows and web-role registration.
- [Excel Online (Business) connector](https://learn.microsoft.com/en-us/connectors/excelonlinebusiness/): throttling and concurrent-edit limitations.
- [Office Scripts limits](https://learn.microsoft.com/en-us/office/dev/scripts/testing/platform-limits): payload and timeout limits.
- [Flow concurrency](https://learn.microsoft.com/en-us/power-automate/guidance/coding-guidelines/optimize-power-automate-triggers) and [child flows](https://learn.microsoft.com/en-us/power-automate/create-child-flows): shared executor design.
- [HTTP trigger authentication](https://learn.microsoft.com/en-us/power-automate/oauth-authentication): tenant-authenticated defaults versus signed-URL access.
