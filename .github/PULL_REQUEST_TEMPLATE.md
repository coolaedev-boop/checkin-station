## Summary

Describe what this pull request changes and why.

## Area Changed

- [ ] Shared C++ App (`app/`)
- [ ] ESP32-P4 Firmware (`firmware/`)
- [ ] macOS Simulator (`simulator/`)
- [ ] Microsoft Backend (`power-platform/`)
- [ ] Google Apps Script Backend (`apps-script/`)
- [ ] Enclosure CAD / Print Profiles (`cad/`)
- [ ] Documentation / READMEs

## Verification Checklist

- [ ] Ran `make -C simulator/bess test` (if `app/`, `firmware/`, or `simulator/` changed)
- [ ] Ran `node --test power-platform/tests/*.test.mjs` (if `power-platform/` or `apps-script/dashboard/Dashboard.html` changed)
- [ ] Confirmed no secrets (`secrets.local.h`, device tokens, signed flow URLs) are staged
- [ ] Updated relevant README or `docs/` pages if behavior or commands changed
