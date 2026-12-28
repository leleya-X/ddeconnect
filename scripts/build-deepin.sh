#!/bin/bash
# SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# Build the headless KDE Connect backend for Deepin 27.
set -e

REPO="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO/build}"
BUILD_TYPE="${BUILD_TYPE:-Release}"
JOBS="${JOBS:-$(nproc)}"

cmake -S "$REPO" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_INSTALL_LIBDIR=lib/x86_64-linux-gnu \
    -DBUILD_TESTING=OFF

cmake --build "$BUILD_DIR" -j"$JOBS"

echo "built Deepin KDE Connect backend in $BUILD_DIR"
echo "install with: cmake --install $BUILD_DIR"
