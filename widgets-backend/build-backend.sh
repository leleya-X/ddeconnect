#!/bin/bash
# SPDX-License-Identifier: MIT
# Build the Qt 6 QML bridge used by the ddeconnect desktop widget.
set -e

HERE="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${BUILD_DIR:-$HERE/build}"
JOBS="$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)"

cmake -S "$HERE" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" -j"$JOBS"

echo "built: $BUILD_DIR/libddeconnectbackend.so"
echo "probe: $BUILD_DIR/ddeconnect-probe"
