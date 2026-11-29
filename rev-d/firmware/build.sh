#!/bin/bash
# Usage: ./build.sh <serial|panel|bess> <rev3_x|rev1_3> [idf.py args...]   (default action: build)
# Override IDF_TOOLS_PATH / IDF_COMPONENT_CACHE_PATH to use a durable toolchain location.
# REVD_IDF: an ESP-IDF v5.5.5 checkout (default build/esp-idf). REVD_BUILD_ROOT: where build
# folders go (default build/). Both help when ~/Documents is iCloud-synced: files evicted to
# the cloud read at a few per second, so keep IDF and the build output on local disk.
set -euo pipefail
export IDF_TOOLS_PATH=${IDF_TOOLS_PATH:-/private/tmp/rev-d-idf-tools}
export IDF_COMPONENT_CACHE_PATH=${IDF_COMPONENT_CACHE_PATH:-/private/tmp/rev-d-registry-cache}
fw=$(cd "$(dirname "$0")" && pwd)
app=${1:?app: serial, panel or bess}
profile=${2:?profile: rev3_x or rev1_3}
shift 2
source "${REVD_IDF:-$fw/build/esp-idf}/export.sh" > /dev/null 2>&1
if [[ "$app" == "panel" || "$app" == "bess" ]]; then
    cd "$fw/$app"
    defaults="../sdkconfig.defaults;../sdkconfig.defaults.$profile;sdkconfig.defaults"
else
    cd "$fw"
    defaults="sdkconfig.defaults;sdkconfig.defaults.$profile"
fi
build="${REVD_BUILD_ROOT:-$fw/build}/$app-$profile"
idf.py -B "$build" -D "SDKCONFIG=$build/sdkconfig" -D "SDKCONFIG_DEFAULTS=$defaults" "${@:-build}"
