# Deployment progress — 2026-11-13

## Resources verified in the signed-in school account

- Power Platform environment: `6cc19410-c2ab-e863-8dab-8d7dd80da602`.
- Existing private Power Pages site: **AVTF Dashboard Site**, `https://avtfDashboard.powerappsportals.com`, site ID `35205125-982b-42ea-8d04-6f0d81e96df2`.
- Existing OneDrive workbook: **Equipment Station.xlsx**, in **AVTF Equipment System Library**, document ID `9b6aa5f8-0453-4fd4-9aab-aeaf452f7149`.
- Existing Office Script: **StationWorkbook**. A live execution with `requestJson={"method":"getDashboard","args":[]}`, `role=viewer`, `actor=deployment check` displayed **The script ran successfully**. No application records were changed by this read.

## Created in this setup session

- Unmanaged solution **Equipment Station**, unique name `EquipmentStation`, ID `0e17ec21-70df-f111-84e7-6045bd058330`, using existing **CDS Default Publisher**.
- Saved private manual flow **Station Workbook Executor**. Flow resource ID `4303a09b-9593-b536-28fd-52060426f15e`; Dataverse workflow ID `3d2e3897-72df-f111-84e7-6045bd058330`. Dynamic request/role/actor mappings, four-second throttle, trigger concurrency 1, no script auto-retry, and asynchronous child Response were accepted by the live service. Owner-provided Excel connection was selected through Run-only settings. Full service and parent/child tests are still pending.
- Excel Online (Business) connector authenticated using the signed-in account and exposed the OneDrive/library picker.

## Still pending

Complete and save the executor, persistent guard, viewer/editor/device ingress flows, site registrations and web roles, portal assets/settings, and cloud round-trip tests. The device endpoint, token and verified certificate must be stored only in protected configuration. The station has not been flashed.

This file contains resource identifiers, not credentials. It intentionally contains no signed trigger URL, access token or device secret.
