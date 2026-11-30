#!/bin/bash
# Usage: ./build.sh <serial|panel|bess> <rev3_x|rev1_3> [idf.py args...]   (default action: build)
# Override IDF_TOOLS_PATH / IDF_COMPONENT_CACHE_PATH to use a durable toolchain location.
# REVD_IDF: an ESP-IDF v5.5.5 checkout (default build/esp-idf). REVD_BUILD_ROOT: where build
# folders go (default build/). Both help when ~/Documents is iCloud-synced: files evicted to
# the cloud read at a few per second, so keep IDF and the build output on local disk.
set -euo pipefail
export IDF_TOOLS_PATH=${IDF_TOOLS_PATH:-$HOME/.cache/rev-d-idf-tools}
export IDF_COMPONENT_CACHE_PATH=${IDF_COMPONENT_CACHE_PATH:-$HOME/.cache/rev-d-registry-cache}
fw=$(cd "$(dirname "$0")" && pwd)
app=${1:?app: serial, panel or bess}
profile=${2:?profile: rev3_x or rev1_3}
shift 2
idf=${REVD_IDF:-$fw/build/esp-idf}
# Espressif's fix for the PPA hang with rotated partial flushes (esp_lvgl_adapter README).
# The app's TRIPLE_PARTIAL + 270° display needs it; applied once per ESP-IDF checkout.
if ! grep -q "Rev D: Espressif's temporary fix" "$idf/components/esp_driver_ppa/src/ppa_srm.c"; then
    git -C "$idf" apply "$fw/patches/esp-idf-v5.5.5-ppa-hang.patch"
fi
source "$idf/export.sh" > /dev/null 2>&1
if [[ "$app" == "panel" || "$app" == "bess" ]]; then
    cd "$fw/$app"
    defaults="../sdkconfig.defaults;../sdkconfig.defaults.$profile;sdkconfig.defaults"
else
    cd "$fw"
    defaults="sdkconfig.defaults;sdkconfig.defaults.$profile"
fi
build="${REVD_BUILD_ROOT:-$fw/build}/$app-$profile"
status=0
idf.py -B "$build" -D "SDKCONFIG=$build/sdkconfig" -D "SDKCONFIG_DEFAULTS=$defaults" "${@:-build}" || status=$?
# The component manager writes local components (components/esp_lvgl_adapter) into
# dependencies.lock with an absolute path; keep this machine's folders out of the repo.
if [[ -f dependencies.lock ]]; then
    P="$PWD/" perl -pi -e 's#\Q$ENV{P}\E##g' dependencies.lock
fi
exit $status
