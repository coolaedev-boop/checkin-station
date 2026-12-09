[← Back to AVTF B.E.S.T. Root](../README.md)

# Google Apps Script Backend (`apps-script/`)

The Google Sheets + Apps Script backend for **AVTF B.E.S.T.** (serves as a fast fallback/alternative to the Microsoft backend in [`power-platform/`](../power-platform/README.md)) and holds the **shared web dashboard HTML source**.

| File | Purpose |
|---|---|
| [`station/Code.gs`](station/Code.gs) | Bound to your Google Sheet. Acts as the single JSON API writer/reader for the handheld station, Google Drive item photos, and dashboard data. |
| [`dashboard/Dashboard.html`](dashboard/Dashboard.html) | **Shared web dashboard UI source.** Used directly by Google Apps Script *and* compiled by [`power-platform/tools/build.mjs`](../power-platform/tools/build.mjs) into the Microsoft web dashboard. |
| [`dashboard/Code.gs`](dashboard/Code.gs) | Thin school-account web app wrapper that serves `Dashboard.html` and proxies requests to the station script. |

---

## API Endpoints (`station/Code.gs`)

Every call requires the matching token (`TOKEN` for stations, `DASHBOARD_TOKEN` for read-only dashboard views, `ADMIN_TOKEN` for editors):

| Method | Action / Type | Token | Description |
|---|---|---|---|
| `GET` | `?action=snapshot` | `TOKEN` | Returns active `Items`, `Roster`, `Projects`, `dataVer`, and item `ImageHash` values. |
| `GET` | `?action=image&barcode=B` | `TOKEN` | Returns one item JPEG photo (base64, ≤ 48 KB) from Drive/Sheet cache. |
| `GET` | `?action=images&barcodes=A,B` | `DASHBOARD_TOKEN` | Fetches up to 40 item photos in one dashboard request. |
| `GET` | `?action=dashboard` / `admin` | `DASHBOARD_TOKEN` / `ADMIN_TOKEN` | Loads live dashboard state or full editable tables. |
| `POST` | `{type: "event", action, barcode, class, person, project}` | `TOKEN` | Logs a `checkin` or `checkout` event and updates item status/holder. |
| `POST` | `{type: "project", name, class, by}` | `TOKEN` | Adds a new project typed on the terminal's Sign-In screen. |
| `POST` | `{type: "metrics", ...}` | `TOKEN` | Records battery, memory, Wi-Fi RSSI, temperature, and add-on status; returns `{ok, dataVer}`. |
| `POST` | `{type: "admin", op, editor, ...}` | `ADMIN_TOKEN` | Editor CRUD operations from the web dashboard. |

---

## Deployment Checklist

> [!WARNING]
> **Rotate tokens before deploying.** Before pasting `station/Code.gs` into your Google Sheet's Apps Script editor, replace `TOKEN`, `DASHBOARD_TOKEN`, and `ADMIN_TOKEN` with freshly generated random strings. Never commit your live tokens or `/exec` URL back into Git.

1. Create a Google Sheet and open **Extensions → Apps Script**.
2. Paste [`station/Code.gs`](station/Code.gs), set fresh `TOKEN`, `DASHBOARD_TOKEN`, and `ADMIN_TOKEN` values, and save.
3. Run **`setup()`** once from the editor. It creates the required tabs (`Items`, `Roster`, `Projects`, `Log`, `Metrics`, `Firmware`, `Changes`, `Categories`), formats barcode/ID columns as Plain Text (preserving leading zeros), and initializes the Drive folders for item photos.
4. Click **Deploy → New deployment → Web app**:
   - **Execute as:** `Me`
   - **Who has access:** `Anyone`
5. Copy the `/exec` URL into `SCRIPT_URL` and your `TOKEN` into `API_TOKEN` inside your local git-ignored [`app/config/secrets.local.h`](../app/config/secrets.example.h) (leave `POWER_AUTOMATE_URL` commented out to use Google).
6. After any future script edit, choose **Deploy → Manage deployments → Edit → New version → Deploy**.
