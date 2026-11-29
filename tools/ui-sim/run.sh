#!/bin/sh
# UI simulator + host regression tests for macOS / Linux (run.ps1 is the Windows version).
#
#   sh tools/ui-sim/run.sh            build, then run the UI simulator and the host tests
#   sh tools/ui-sim/run.sh --bench    also run the inventory lookup benchmark
#
# Needs a C/C++ compiler (cc/c++: clang or gcc) and nothing else. It does not download
# anything: it compiles the exact LVGL 9.2.2 and ArduinoJson 7.4.3 that PlatformIO already
# put in .pio/libdeps/station (run one `pio run` first if that folder is missing).
# Objects and binaries go to tools/.cache/ui-sim-posix (git-ignored); screenshots (BMP)
# land in tools/ui-sim/out.
#
# The simulator runs single-threaded and its std::mutex stub does nothing, so these tests
# check logic and ordering only. They cannot prove anything about concurrency.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
cd "$root"
libs=.pio/libdeps/station
lvgl=$libs/lvgl
json=$libs/ArduinoJson/src
cache=tools/.cache/ui-sim-posix
out=tools/ui-sim/out
for need in "$lvgl/lvgl.h" "$json/ArduinoJson.h"; do
  [ -f "$need" ] || { echo "Missing $need: run 'pio run' once so PlatformIO fetches the pinned libraries." >&2; exit 2; }
done
grep -q '"version": "9.2.2"' "$lvgl/library.json" || { echo "Expected LVGL 9.2.2 in $lvgl" >&2; exit 2; }
mkdir -p "$cache/obj" "$out"
CC=${CC:-cc}
CXX=${CXX:-c++}
JOBS=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)
INC="-DLV_CONF_INCLUDE_SIMPLE -Itools/ui-sim/stubs -I$lvgl"
CFLAGS="-O1 -std=gnu99 -w $INC"
CXXFLAGS="-O1 -std=gnu++17 -Wall -Wno-misleading-indentation -Wno-unknown-warning-option $INC -I$json -Isrc -Iinclude -Itools/ui-sim"

# ---- Makefile: LVGL objects are built once; the app rebuilds when a source or header changes --
obj() { echo "$cache/obj/$(echo "$1" | tr '/.' '__').o"; }
mk=$cache/Makefile
{
  echo "CFLAGS = $CFLAGS"
  echo "CXXFLAGS = $CXXFLAGS"
  echo "HEADERS = $(find src include tools/ui-sim -name '*.h' -o -name mutex | sort | tr '\n' ' ')"
  echo "CONF = include/lv_conf.h tools/ui-sim/stubs/lv_conf.h"
  echo "all: $cache/sim $cache/host_tests"
  lvObjs=""
  for s in $(find "$lvgl/src" -name '*.c' | sort); do
    o=$(obj "$s"); lvObjs="$lvObjs $o"
    printf '%s: %s $(CONF)\n\t%s $(CFLAGS) -c %s -o %s\n' "$o" "$s" "$CC" "$s" "$o"
  done
  appObjs=""
  for s in src/Inventory.cpp src/Ui.cpp tools/ui-sim/main.cpp tools/ui-sim/fakes.cpp $(find src/ui -name '*.cpp' -o -name '*.c' | sort); do
    o=$(obj "$s"); appObjs="$appObjs $o"
    case "$s" in
      *.c) printf '%s: %s $(HEADERS) $(CONF)\n\t%s $(CFLAGS) -c %s -o %s\n' "$o" "$s" "$CC" "$s" "$o" ;;
      *)   printf '%s: %s $(HEADERS) $(CONF)\n\t%s $(CXXFLAGS) -c %s -o %s\n' "$o" "$s" "$CXX" "$s" "$o" ;;
    esac
  done
  printf '%s:%s%s\n\t%s -o $@ $^\n' "$cache/sim" "$appObjs" "$lvObjs" "$CXX"
  # Host tests for the pieces that need no LVGL (inventory index, line framing, timing reports)
  printf '%s: tools/ui-sim/host_tests.cpp src/Inventory.cpp tools/ui-sim/host_fakes.cpp $(HEADERS)\n' "$cache/host_tests"
  printf '\t%s $(CXXFLAGS) -o $@ tools/ui-sim/host_tests.cpp src/Inventory.cpp tools/ui-sim/host_fakes.cpp\n' "$CXX"
} > "$mk"
make -s -j "$JOBS" -f "$mk"

status=0
echo "== UI simulator =="
"$cache/sim" "$out" || status=1
echo "== Host tests =="
"$cache/host_tests" || status=1
if [ "${1:-}" = "--bench" ]; then
  echo "== Inventory lookup benchmark (host CPU, not the ESP32-S3) =="
  $CXX -O2 -std=gnu++17 $INC -I$json -Isrc -Iinclude -Itools/ui-sim -o "$cache/bench" \
    tools/ui-sim/bench_inventory.cpp src/Inventory.cpp tools/ui-sim/host_fakes.cpp
  "$cache/bench"
fi
exit $status
