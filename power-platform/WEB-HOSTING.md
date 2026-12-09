# Dashboard hosting without Power Pages (current setup)

The dashboard HTML/CSS/JS is served by a Power Automate flow, so no Power Pages site, Entra sign-in app or admin consent is needed.

| Piece | What it is |
|---|---|
| **Station Web** (flow, HTTP GET, "Anyone") | Returns `web/Dashboard.web.html` as `text/html`. This URL is the dashboard link. |
| **Station Web API** (flow, HTTP POST, "Anyone") | The data API. Checks the access code, picks the role (`viewer` / `editor`), calls the single *Station Workbook Executor*. |
| **Access codes** | Two random codes (`ABCD-EFGH-JKLM-NPQR`). Viewer code = read only. Editor code = full edit. Stored only in the API flow (secure input) and `~/.station-secrets/`. |
| **Stations** | ESP32 -> *Station Device* flow -> Executor. One token per station, valid only with that station's ID: the S3 `F8C3DBA172E0` (token in `~/.station-secrets/device_token.txt`) and the Rev D `80F1B2D5F47A` (`revd_device_token.txt`). Both are in the flow's `Token_ok` Compose. |

Both flow URLs share one host, so the page calls the API with no CORS. The page sends `Referrer-Policy: no-referrer` so its URL (which carries the trigger signature) is not leaked to the font/CDN hosts it loads.

## Security model (read this)
* The **page URL is a capability link**: anyone who has it can load the page, but sees **no data** without a code. Share the link only with people who should be able to ask for the code.
* The editor/viewer **codes replace the Google "signed in with a school account" check**. Anyone with a code has that access, and a code cannot be tied to one person. The "Your name" box only labels the change history (self-reported).
* Codes are 16 characters from a 32-letter alphabet (80 bits). The API URL is embedded in the page, so treat it like a password too.
* **Rotate** a code any time: generate new ones, rebuild the flow definitions, PATCH the API flow (steps below). Old codes stop working immediately; browsers that remembered one are asked again.

## Rebuild / redeploy
```
node tools/build.mjs                    # regenerates web/Dashboard.web.html (placeholder for the API URL)
node tools/web-flow.mjs <editor-code-file> <viewer-code-file> <api-url-file> <out-dir>
```
`web-flow.mjs` writes `api_flow.json` and `page_flow.json` (they contain the codes and API URL: keep `<out-dir>` outside the repo). Then update the two flows' `clientdata` in Dataverse (`workflows` table, `PATCH ... If-Match: *`), or paste via the designer. The trigger URLs do not change when you update a flow. Read each flow's URL from the designer (expand the trigger).

Run `node --test tests/*.test.mjs` before deploying.

## OneDrive read cache

The executor can add `"wantCache":true` to its trusted script request. Forward only `result` to the original caller. Strip client-supplied cache flags before calling the script. With the flag, a successful write returns the following envelope. A retry, failed write, no-op or ordinary read returns only `{"result":...}`. Without the flag the script returns the original result directly.

```json
{"result":{"ok":true},"cache":{"dataVer":42,"snapshot":"{...}","dashboard":"{...}","photos":{"set":[{"barcode":"00123","hash":"I-00000001-42","jpg":"..."}],"removed":[]}}}
```

Store the snapshot and dashboard strings as JSON file contents. The optional `cache.photos` contains raw base64 JPEGs and obsolete hashes on photo changes. Publish new files before the JSON that references them. Serialize publication in workbook write order.

To initialize or repair the cache, run `{"method":"cache"}` as maintenance. This returns `{"result":{"ok":true},"cache":{"dataVer":42,"snapshot":"{...}","dashboard":"{...}"}}` without writing a receipt. Add `"args":[{"photos":"all","offset":0}]` for a photo page. Each page includes `cache.photos.set`, an empty `removed` array, and `nextOffset` (the next numeric offset, or `null` on completion). Seed pages between writes or restart if the version changes. If a photo write plus its cache delta exceeds the response limit, it returns a capacity error before committing. Split the batch and retry.

## Known limits
* **Speed:** until the cache-serving flow is deployed, every dashboard call goes through Excel's *Run script* action, which takes about 15 to 35 seconds. The page loads data about 20 seconds after the code is accepted, and the dashboard refreshes every five minutes. Google Apps Script was much faster.
* **Excel script runtime:** do not spread a `Set` (`[...new Set(x)]`). Excel's script engine throws `Invalid array length`. A test guards this.
* **Executor guard:** the *Station Workbook Executor* sets `ExecutorGuard` to `Busy` while it runs and only sets `Ready` on success. If *Run script* fails (for example a bad script paste), the guard stays `Busy` and every later call fails until someone sets item 1 of the `ExecutorGuard` list back to `Ready` (SharePoint list in the owner's OneDrive site). Fix the cause first, then reset. It also happens with no fault of ours: on 2026-12-07 Excel's *Run script* returned `502 BadGateway` ("The server experienced an issue and couldn't run the script. Please try again") and the guard stayed `Busy` until it was reset. To diagnose, open the failed Executor run and read the *Run script* output. Every Executor run after that ends in about 0.5 s as `Terminated`, and the API answers 504.
* **Pasting the script into Excel's editor:** select-all, check the selection, delete, then paste. A paste that does not replace the old text corrupts the saved script (compile error `TS1011`).
* The Google migration contains 116 original 120 × 120 baseline JPEGs. The initial import stopped after 52 photos. The workbook accepts up to 160 × 160 pixels and 48 KB per photo.
