#pragma once
// Opt-in migration. Copy power_platform.local.example.h to power_platform.local.h.
// Legacy Google configuration stays in config.h until cutover.
#if __has_include("power_platform.local.h")
#include "power_platform.local.h"
#endif
#ifndef STATION_POWER_PLATFORM
#define STATION_POWER_PLATFORM 0
#endif
#ifndef POWER_AUTOMATE_URL
#define POWER_AUTOMATE_URL ""
#endif
#ifndef POWER_AUTOMATE_DEVICE_TOKEN
#define POWER_AUTOMATE_DEVICE_TOKEN ""
#endif
#ifndef POWER_AUTOMATE_ROOT_CA
#define POWER_AUTOMATE_ROOT_CA ""
#endif
#if STATION_POWER_PLATFORM
static_assert(sizeof(POWER_AUTOMATE_URL) > 1, "Configure the device ingress HTTPS URL");
static_assert(sizeof(POWER_AUTOMATE_DEVICE_TOKEN) > 1, "Configure a fresh device token");
static_assert(sizeof(POWER_AUTOMATE_ROOT_CA) > 1, "Configure the endpoint's trusted root CA PEM");
#endif
