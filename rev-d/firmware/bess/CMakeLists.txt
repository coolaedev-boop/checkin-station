# AVTF B.E.S.T. v2026.2 on the Waveshare ESP32-P4-WIFI6-Touch-LCD-5.
# Build from rev-d/firmware: ./build.sh bess <rev3_x|rev1_3> [idf.py args]
cmake_minimum_required(VERSION 3.22)
set(IDF_TARGET esp32p4)
set(PROJECT_VER "2026.2")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(bess)
