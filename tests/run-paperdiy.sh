#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
build_dir=$(mktemp -d "${TMPDIR:-/tmp}/sim-paperdiy.XXXXXX")
trap 'rm -rf "$build_dir"' EXIT
c++ -std=c++20 -Wall -Wextra -Wno-unused-parameter \
  -DSIMULATOR_DEVICE_PAPERDIY \
  -Itests/native-stubs -Isrc $(sdl2-config --cflags) \
  tests/paperdiy-input.cpp src/HalGPIO.cpp src/HalClock.cpp src/HalTiltSensor.cpp \
  src/HalFrontlight.cpp src/SimLog.cpp tests/native-stubs/Screenshot.cpp \
  $(sdl2-config --libs) -o "$build_dir/paperdiy"
"$build_dir/paperdiy"
