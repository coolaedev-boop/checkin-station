# Security Policy

## Keeping Credentials Out of Git

This project uses local, git-ignored files for deployment secrets:

- **`app/config/secrets.local.h`** (git-ignored) — Holds your Wi-Fi SSID/password, Settings PIN, and either your Microsoft Power Automate signed URL + device token or your Google Apps Script URL + API token. Start by copying [`app/config/secrets.example.h`](app/config/secrets.example.h).
- **Power Automate Web Hosting** — Access codes and generated flow definitions must stay outside the repository (see [`power-platform/WEB-HOSTING.md`](power-platform/WEB-HOSTING.md)).
- **Google Apps Script (`apps-script/station/Code.gs`)** — If you deploy the Google fallback backend, replace `TOKEN`, `DASHBOARD_TOKEN`, and `ADMIN_TOKEN` with freshly generated random secrets before deploying, and never reuse tokens across public repositories.

## Reporting a Vulnerability

If you find a security issue in the firmware, cloud backend, or web dashboard:

1. **Do not** open a public GitHub issue containing live tokens, signed URLs, or exploit steps.
2. Use GitHub's private vulnerability reporting on this repository (Security tab → **Report a vulnerability**) or contact the repository owner directly.
3. Include the affected component, reproduction steps, and any suggested fix.
