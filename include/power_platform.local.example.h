#pragma once
#define STATION_POWER_PLATFORM 1
// Private URL from the DEVICE ingress flow. Preserve its entire query string.
#define POWER_AUTOMATE_URL ""
// New random device-only secret, matching the protected flow configuration.
#define POWER_AUTOMATE_DEVICE_TOKEN ""
// Obtain and verify the root CA for the actual generated endpoint using your IT
// trust store / issuer documentation. Do not use a leaf certificate or setInsecure.
// Write the PEM as one string literal per line (a multi-line raw string does not compile with this
// toolchain). For *.environment.api.powerplatform.com the anchor is DigiCert Global Root G2.
#define POWER_AUTOMATE_ROOT_CA \
  "-----BEGIN CERTIFICATE-----\n" \
  "...base64 lines, each ending in \\n..." \
  "-----END CERTIFICATE-----\n"
