# Microsoft migration plan

1. Preserve the Google implementation and current local changes. Generate the Power Pages version from the full existing Dashboard.html, replacing the RPC and navigation runtime.
2. Put the application data in an Excel workbook on SharePoint/OneDrive for Business. A typed Office Script handles validation, snapshots, dashboard reads, edits, audit history and device events. A durable write-ahead journal makes interrupted workbook updates recoverable under a single writer.
3. Route viewer, editor and device flows through **one** serialized executor. Roles are assigned by entry flows, never by browser JSON. Register separate viewer/editor flows with Power Pages web roles. Authenticate the station before forwarding any request. A persistent SharePoint guard fails closed after executor timeouts.
4. Link Excel directly: pause the executor before manual workbook edits, then reconcile before resuming. Excel does not support concurrent manual and connector writers. Preserve leading zeros and protect formula-like user input.
5. Add opt-in Microsoft transport to ESP32: HTTPS POST including snapshot reads, certificate validation, stable event request IDs, longer timeout and slower telemetry. Keep the existing Google configuration working until cutover.
6. Test business rules, role isolation, idempotency, recovery, RPC coverage and generated assets locally; compile firmware where available. Live tenant acceptance requires actual Microsoft connections and a station.

## Scope and constraints

- Keep the current dashboard screens and CRUD/bulk/CSV/labels/categories/new-year workflows.
- Five-minute visible-page refresh instead of ten-second polling. All viewers/devices share the Excel connection's 1,600 Run script calls/day and 3 calls/10 seconds. Enforce a four-second delay in the single executor. One 24-hour station (snapshot + telemetry every five minutes) costs about 576 calls/day before events. Every continuously visible dashboard adds 288 reads/day, plus admin and image reads. Larger installations require cached reads/Dataverse, not more Excel polling.
- Small-workbook implementation: bounded snapshots/journal and chunked item photos; fail before commit if capacity is exceeded. Archive/export old logs to a separate workbook when capacity is reached.
- The checked-in ESP32 code has no OTA or remote image downloader despite the old dashboard's controls/comments. Preserve item photos for the dashboard. Firmware rollout must not pretend to work; disable that control and document USB deployment until an OTA subsystem is implemented.
- No tenant resources are created and no station flashed by a local code migration. Cloud-flow templates are assembly references, not a fabricated exported Power Platform solution.

## Acceptance

A check-out reaches Excel once despite retries, appears on Power Pages, and an editor's subsequent change appears in the next ESP32 snapshot. Viewer and station routes cannot invoke editor methods. A stale edit is rejected, checked-out items cannot be archived, workbook edits receive new revisions during reconciliation, and an interrupted commit is recovered before any new operation.

## Request routing and authorization

| Caller | Entry flow (who may call it) | Role constant sent to executor | Methods the Office Script allows for that role |
| --- | --- | --- | --- |
| Signed-in viewer page | Station Viewer (web roles Equipment Viewers, Equipment Editors) | `viewer` | `getDashboard`, `getItemImage`, `getItemImages` |
| Signed-in editor page | Station Editor (web role Equipment Editors only) | `editor` | viewer methods plus `getAdminData`, `saveRecord`, `saveStudents`, `saveItems`, `setArchived`, `setArchivedMany`, `saveCategories`, `startNewYear`, `checkInItem`; `unlockStation`/`uploadFirmware`/`setFirmwareTarget` answer `unsupported` |
| ESP32 | Station Device (signed URL + device token + device ID, checked before anything else) | `station` | `snapshot`, `event`, `metrics`, `project`, `image` |
| Workbook owner | runs the executor or script by hand with flows stopped | `maintenance` | `setup`, `reconcile` |

Authorization is checked twice: Power Pages refuses an unregistered web role at the flow endpoint, and the script refuses a method outside the role's list. `getSession` is answered in the page from Liquid and is a display hint only. The old station PIN is not used for authorization.

All four rows end in the same **Station Workbook Executor** (trigger concurrency 1, four-second spacing, no connector retry, persistent guard). There is no second path to the workbook.

## Retry and failure contract

| Situation | Browser | Station |
| --- | --- | --- |
| Committed | flow returns `{result:"<script JSON>"}` | HTTP 200 with the script JSON (`{ok:true}` for a scan) |
| Refused by a rule (conflict, duplicate, gone) | same envelope, `{ok:false,error,code}` shown to the editor | HTTP 200 `{ok:false}`; firmware drops it |
| Not signed in / wrong role / wrong token | HTTP 401/403 from Power Pages | HTTP 403 |
| Timeout, throttling, executor locked, workbook full | request fails; the page keeps the same `requestId` for the retry | HTTP 5xx/429; firmware keeps the scan and retries with the same `requestId` |

A repeated `requestId` with the same body returns the stored result without writing again; with a different body it is refused.

## Call budget (one Excel connection, 1,600 Run script calls/day, 3 per 10 seconds)

| Source | Calls/day |
| --- | --- |
| One station, 24 h: snapshot + telemetry every five minutes | about 576 |
| Each dashboard tab left visible for 24 h | 288 |
| Each scan, edit, photo batch, manual refresh | 1 |

One station plus two always-open dashboards already uses about 1,150 before any scans. This is a small-deployment design; nothing here is realtime.

## Work order (all done locally unless marked)

1. `office-scripts/engine.ts` (rules) and `workbook.ts` (Excel I/O, journal) -> generated `StationWorkbook.ts`.
2. `power-pages/station-platform.js` adapter (inlined by the build) and generated `Dashboard.webtemplate.html`.
3. `power-automate/` blueprint, workflow-definition skeletons, schema, examples.
4. Tests in `tests/`, run with `node --test`.
5. Tenant assembly and acceptance per SETUP.md. **Not done by this code change.**
