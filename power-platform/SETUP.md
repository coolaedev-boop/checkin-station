# Create and connect the Microsoft deployment

No Microsoft environment exists yet. Follow these steps with your school Microsoft account and an administrator where required. No live site, workbook, flow, connection, paid subscription, or device flash has been created by this repository change.

## 1. Establish the environment

1. Have school IT confirm Power Pages, a Power Platform environment with Dataverse, Power Automate (including the HTTP trigger/child-flow scenario), Excel Online (Business), and Office Scripts are permitted and licensed. Do not assume ordinary school Excel access includes all of these features. Check DLP policies for the connector combination before building flows.
2. Create/select a development environment in Power Platform. Create a solution named **Equipment Station**. Put all four flows below in this same solution.
3. Create a SharePoint document library folder or OneDrive for Business folder restricted to equipment administrators. Create a **blank** workbook named `Equipment Station.xlsx`. Viewers use the website; they do not need workbook access. Editors only need workbook access if they will edit Excel directly.
4. In Excel on the web, open Automate → New Script. Replace the sample with `office-scripts/StationWorkbook.ts`, name it **StationWorkbook**, and save. Resolve any tenant editor errors before proceeding.
5. Run the script once with `requestJson = {"method":"setup"}`, `role = maintenance`, `actor = workbook owner`. It creates the application tables and hidden recovery sheets. Never run setup over the Google-export workbook. Setup refuses nonempty reserved sheets.
6. Add one test item to `Station_Items` using Barcode `00123`, Name `Test camera`, Status `In`, Active `true`. Run the script with `requestJson = {"method":"reconcile","requestId":"initial-reconcile-001"}`, `role = maintenance`, `actor = workbook owner`. Reconciliation supplies missing IDs and revisions. Every later reconciliation needs a new requestId.

## 2. Build the shared workbook executor first

Use `power-automate/flows.json` as the assembly specification and `power-automate/workflow-definitions.json` to check each action's **Peek code** (trigger kinds, input keys `text`/`text_1`/`text_2`, run-after, expressions). Neither is an exported/importable solution; a real solution export can only be produced after these resources exist in the tenant.

1. In the solution, create an instant flow **Station Workbook Executor**, trigger **Manually trigger a flow**. Add Text inputs named `request`, `role`, and `actor`.
2. In trigger settings, turn concurrency control on and set degree of parallelism to **1**. This must be the SINGLE executor used by all callers. One lock per viewer/editor/device flow would not protect the workbook.
3. Create an administrator-only SharePoint list **ExecutorGuard** with a single-line text column named **State**. Add one item with State `Ready`; record its item ID. Give only the executor connection owner access. In the executor, add SharePoint **Get item** for that fixed item. If State is not exactly `Ready`, Terminate as Failed BEFORE any Excel action. Otherwise use **Update item** to set State to `Busy`. This guard must be acquired inside the shared concurrency-1 executor. Failure to read/update it must fail closed.
4. Add Schedule → Delay: **4 seconds**. This spaces the Excel calls for the shared connection.
5. Add Excel Online (Business) → **Run script**. Select the actual location, document library/drive, workbook, and saved StationWorkbook script. Map:
   - `requestJson` ← trigger Text input **request**
   - `role` ← trigger Text input **role**
   - `actor` ← trigger Text input **actor**
6. Set this action's retry policy to **None**. A timeout may leave the Office Script executing; do not allow automatic connector retries or a second writer to overlap it. See recovery below.
7. Configure the child response action with `operationOptions: "Asynchronous"` (Response settings). Microsoft rejects trigger concurrency control together with a synchronous Response. Entry flows must use native **Run a Child Flow** and wait for its completed result; an HTTP 202 alone must never acknowledge a station scan. Verify the parent/child response behavior in the live tests. After Run script SUCCEEDS only, update the guard item back to `Ready`. On any script failure/timeout leave it `Busy`; do not reset in a finally/failure branch. Then add **Respond to a Power App or flow**, Text output named **result**, with the Run script **result** dynamic content. Expression if the action is named Run_script: `body('Run_script')?['result']`.
8. In run-only settings use the embedded owner/service-account Excel connection, not a connection supplied by each caller. Do not share executor run privileges with students. Only administrators and solution parent flows invoke it; it accepts a trusted role, so it is not a public API.
9. Test by manually running the executor with `request = {"method":"getDashboard","args":[]}`, `role = viewer`, `actor = test`. It should return JSON text with `ok:true` and `totalItems:1`.

**Timeout procedure:** The journal assumes one Office Script at a time; the persistent guard prevents new calls after ambiguous completion. If an executor Run script call times out, the guard stays Busy so queued/future runs fail before Excel. Stop the executor and ingress flows; wait until the original run is confirmed finished/terminated, then manually reset the guard to Ready before restarting. The next execution replays any committed journal. A connector timeout is not proof that the remote script stopped. Do not run the script manually alongside the executor.

## 3. Create the Power Pages site and entry flows

1. Create a development Power Pages site in the same environment. Configure the school's Microsoft Entra sign-in provider (your administrator supplies the actual tenant settings). Disable open/public access to equipment pages and do not assign anonymous users access to these flows.
2. Create web roles **Equipment Viewers** and **Equipment Editors**. Assign approved contacts to the appropriate roles; do not equate every registered contact with an editor. Set page permissions on the dashboard for these roles.
3. In the site's Set up → Integrations → Cloud flows, create a solution-aware flow **Station Viewer** using **When Power Pages calls a flow**. Add one Text input exactly named **request**. Add **Run a Child Flow** pointing to Station Workbook Executor:
   - request = the trigger's request dynamic content
   - role = literal `viewer`
   - actor = literal `Power Pages viewer`
4. Add **Return value(s) to Power Pages** with one Text output exactly named **result**, mapped to the child's result. Keep it as JSON TEXT, not an object and not double-encoded.
5. Create **Station Editor** the same way, but use literal role `editor` and actor `Power Pages editor`. Do not read role, actor or email from the submitted JSON.
6. Register Station Viewer with BOTH Equipment Viewers and Equipment Editors. Register Station Editor with ONLY Equipment Editors. Registering the flow with the site is a required separate step; hiding buttons is not authorization.
7. Leave trigger secure-inputs off for these Power Pages triggers: Microsoft documents that this input mode isn't supported there. Restrict flow run history to administrators because requests contain student data. No credentials are submitted by this UI.
8. Record each registered flow's site endpoint GUID (from `/_api/cloudflow/v1.0/trigger/<guid>`). Use the GUID from the SITE registration URL, not a guessed solution record ID.

## 4. Install the dashboard

1. In the Power Pages Management app create a Web Template named **Station Configuration**, using `power-pages/Station-Configuration.webtemplate.html`.
2. Create these Site Settings (public configuration only):
   - `Station/ViewerFlowId`: viewer registration endpoint GUID
   - `Station/EditorFlowId`: editor registration endpoint GUID
   - `Station/WorkbookUrl`: browser URL to your workbook (restricted by SharePoint permissions)
3. Do NOT upload `station-platform.js` as a Web File: Dataverse blocks `.js` attachments by default. `tools/build.mjs` inlines the adapter into `Dashboard.webtemplate.html`, so there is no separate file to host.
4. Create a Web Template **Equipment Dashboard**, using `power-pages/Dashboard.webtemplate.html`. Create a Page Template that uses that Web Template and **Use Website Header and Footer = Yes**. This provides Power Pages' authenticated `shell.ajaxSafePost` runtime. The generated dashboard is a fragment, not a second HTML document.
5. Create the dashboard Web Page using that Page Template. Apply the restricted page permissions from step 3. Keep built-in sign-in/navigation accessible.
6. The original UI uses Google Fonts and on-demand libraries for barcode/PDF/scanner features. Review your tenant CSP and school restrictions. If those CDN resources are blocked, host the approved libraries as site Web Files and change the source dashboard URLs before rebuilding. Native manual barcode entry remains available. No Google Apps Script or Google login is required.
7. Preview as a viewer and an editor. A viewer should see the live dashboard but cannot call the editor endpoint even if they manually submit a request. Test that failure, not just hidden controls.

## 5. Create the device ingress

1. Create **Station Device** in the same solution, trigger **When an HTTP request is received**, method POST. Use `power-automate/request.schema.json` as the schema.
2. The supplied firmware uses a signed trigger URL and a device secret, not interactive Entra OAuth. Select the trigger's **Anyone** mode if permitted by school IT. The default tenant-authenticated mode will reject this firmware. If Anyone mode is prohibited, stop here: an approved OAuth-capable gateway/device identity integration is required before deployment.
3. Generate a NEW random secret of at least 32 characters for this device. Store it in protected configuration accessible only to flow owners. Enable secure inputs/outputs on the device trigger, secret retrieval/condition, and any action containing the token. Never use any Google token from this repository.
4. Before running any child flow, compare both `triggerBody()?['token']` against that secret and `triggerBody()?['device']` against the expected device ID. The station ID is produced by `Telemetry::deviceId()`; use the actual station's value. On mismatch return HTTP **403**, Content-Type `application/json`, body `{"ok":false,"error":"forbidden"}`.
5. On match, call Station Workbook Executor with:
   - request = `string(removeProperty(triggerBody(), 'token'))`
   - role = literal `station`
   - actor = the CONFIGURED device ID constant (not a client-supplied identity)
6. After the child completes, return HTTP **200**, Content-Type `application/json`, body `json(<child result dynamic content>)`. This must be a JSON OBJECT, not the portal `{result:"..."}` wrapper. Do not send an early 202: the station only removes a scan after the workbook confirms it.
7. Add a failure response configured to run after the child has failed/timed out/been skipped: HTTP **503**, body `{"ok":false,"error":"Service temporarily unavailable","code":"retry"}`. Before the 200 response, add a Condition: if `json(<child result>)?['code']` equals `capacity`, return HTTP **503** instead. The firmware drops a scan when it receives `{ok:false}` with HTTP 200 and keeps it on 5xx, so a full workbook must not answer 200. Other script refusals (a malformed request) stay HTTP 200.
8. Save and privately copy the full generated HTTP URL, INCLUDING its query string/signature. Do not place this URL in a web file, site setting, screenshot, git file or chat.

## 6. Configure and build the ESP32

1. Copy `include/power_platform.local.example.h` to `include/power_platform.local.h`. It is ignored by git. Fill `POWER_AUTOMATE_URL`, `POWER_AUTOMATE_DEVICE_TOKEN`, and the actual endpoint's verified ROOT CA PEM (`POWER_AUTOMATE_ROOT_CA`). Keep `STATION_POWER_PLATFORM` set to 1.
2. Obtain the trusted root CA through the school's trust store/issuer documentation and confirm it matches the actual generated endpoint. Endpoint hosts and chains vary; do not copy an unrelated sample certificate. The Microsoft path intentionally does not use `setInsecure()` and does not follow redirects with credentials.
3. Build with the existing pinned PlatformIO environment: `pio run -e station`. Flash over USB using the existing project instructions. Do this only after the flow/workbook tests succeed. Wi-Fi and NTP must work before TLS requests can succeed.
4. The first snapshot and periodic telemetry are POST requests. Snapshot/telemetry intervals are five minutes. Scan events upload immediately when connected; retries retain the same request ID. The existing device code has no OTA downloader or cloud image-fetcher.
5. Leave the Google files in place through acceptance. Disabling/removing the local header switches future builds back to the previous Google transport. Rollback also requires reconciling any scans recorded in the new system; do not run two authoritative backends indefinitely.

## 7. Migrate the data and test before cutover

1. Export/back up the Google workbook and photos. Keep that backup read-only. Pause scanning during the final data transfer so no scans fall between systems.
2. With the Microsoft flows stopped, paste VALUES into the new matching Excel tables, matching columns by header. Preserve Barcode/ID as text; verify `00123` still has five digits. Copy Items, Roster, Projects, Categories and, optionally, Log. Do not copy Google secrets, Drive file IDs, formulas, Apps Script settings or firmware binaries.
3. Use ISO-8601 UTC text for Updated/Timestamp fields, e.g. `2026-11-12T15:00:00.000Z`. Clear ImageHash for imported items until photos are uploaded through the migrated dashboard. Google Drive image IDs are not Microsoft images.
4. Run reconciliation through the sole executor (or manually while all flows are stopped), with a fresh requestId and role maintenance. Reconciliation validates records, adds missing IDs and changes edit revisions. Resolve duplicate/invalid rows before reopening clients. Open dashboard tabs must refresh after maintenance.
5. Test a complete round trip using test people/items:
   - Snapshot contains the expected roster, projects and item with its leading-zero barcode.
   - ESP32 checkout appears once in Excel Log and on the dashboard after Refresh.
   - Resend the exact same device event/requestId; Log count must not grow.
   - Editor checks it in; next station snapshot reports `out:false`.
   - Save from two stale editor forms; the second must report a conflict.
   - Viewer cannot invoke Station Editor; invalid device token returns 403; device cannot invoke an editor method.
   - Pause flows, change a name in Excel, reconcile, resume, refresh both clients; the new name must appear.
   - Upload and read an item photo on the dashboard.
   - Save an item whose notes start with `=1+1` and whose barcode is `00123`; open Excel and confirm both cells show that literal text, not a formula result or `123`. The local Excel fake cannot prove this.
   - Scan a barcode that is not in Items: it must appear as "Unknown item", checked out, and be nameable on the dashboard.
   - Simulate executor failure: guard remains Busy and a subsequent call must fail BEFORE invoking Excel. Confirm the old script has stopped, reset guard, then retry.
   - Simulate a lost response and retry; verify one committed change. Inspect run history for connector failures and capacity use.
6. Only after these pass should you point the physical station at the new service for regular use and retire Google writes.

## Maintenance / recovery

- After any change to `office-scripts/engine.ts` or `workbook.ts`, run `node power-platform/tools/build.mjs` and paste the regenerated `StationWorkbook.ts` over the saved script with the executor turned off. A script saved in Excel before the latest build is out of date.

- Stop entry flows and executor, drain/confirm active runs finished, then edit workbook tables. Never edit while an Office Script is running. Preserve hidden sheets and table names.
- If `_Journal!B1` contains READY after interruption, do not alter managed data. Reset the ExecutorGuard item to Ready and resume only once the prior script is stopped; it replays the pending commit before accepting new work.
- Give every reconciliation a NEW requestId. Use the same requestId only to retry the same operation after an ambiguous response.
- Back up the workbook before log/receipt maintenance. Capacity includes archives and receipts; export old history outside the managed workbook. Drain all old device/browser retries before pruning receipts, otherwise an old retry could become a duplicate new event.
- Monitor call totals and failures in Power Automate. Do not increase polling frequency to solve delayed data. Use manual Refresh sparingly and move to a cached/Dataverse architecture when traffic exceeds the documented budget.
