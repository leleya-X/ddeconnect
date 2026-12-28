#!/bin/bash
# SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# Build a system .deb for the headless Deepin KDE Connect backend.
set -e

REPO="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO/build}"
PACKAGE="kdeconnect-dde"
VERSION="$(tr -d '[:space:]' < "$REPO/DDE_VERSION")"
ARCH="$(dpkg --print-architecture)"
DIST="$REPO/dist"

if [ ! -x "$BUILD_DIR/bin/kdeconnectd" ]; then
    echo "error: build first with $REPO/scripts/build-deepin.sh" >&2
    exit 1
fi

ROOT="$(mktemp -d "${TMPDIR:-/tmp}/kdeconnect-dde-pkg.XXXXXX")"
trap 'rm -rf "$ROOT"' EXIT

DESTDIR="$ROOT" cmake --install "$BUILD_DIR" > "$ROOT/install.log" 2>&1

# The static interface archive is only a build-time artifact for the CLI.
rm -f "$ROOT/usr/lib/x86_64-linux-gnu/libkdeconnectinterfaces.a"

DOC_DIR="$ROOT/usr/share/doc/$PACKAGE"
install -d "$DOC_DIR/licenses"
install -d "$DOC_DIR/docs"
install -m 644 "$REPO/DDE-PORT.md" "$DOC_DIR/DDE-PORT.md"
install -m 644 "$REPO/README.md" "$DOC_DIR/README.upstream.md"
install -m 644 "$REPO/docs/deepin-27-widget.png" "$DOC_DIR/docs/deepin-27-widget.png"
cp -a "$REPO/LICENSES/." "$DOC_DIR/licenses/"

cat > "$DOC_DIR/copyright" <<'EOF'
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: kdeconnect
Upstream-Contact: KDE Connect developers
Source: https://invent.kde.org/network/kdeconnect-kde
Comment: This is a Deepin/DDE headless fork based on KDE Connect 25.04.2 plus
 Debian's 25.04.2-1+deb13u1 device-ID handshake patch. Device D-Bus API
 compatibility changes are described in DDE-PORT.md. The desktop frontend is
 the separate DDE widget org.example.kdeconnect.
Files: *
Copyright: KDE Connect contributors
License: GPL-2.0-only or GPL-3.0-only or LicenseRef-KDE-Accepted-GPL
 The complete upstream license texts are installed in
 /usr/share/doc/kdeconnect-dde/licenses/.
EOF
chmod 644 "$DOC_DIR/copyright"

DEPENDS="$(python3 "$REPO/scripts/gen-depends.py" "$ROOT")"
if [ -z "$DEPENDS" ]; then
    echo "error: could not determine runtime dependencies" >&2
    exit 1
fi

INSTALLED_SIZE="$(du -sk "$ROOT" | awk '{print $1}')"

install -d "$ROOT/DEBIAN"
cat > "$ROOT/DEBIAN/control" <<EOF
Package: $PACKAGE
Version: $VERSION
Architecture: $ARCH
Maintainer: Deepin Plugin Research Contributors <lux1122@localhost>
Installed-Size: $INSTALLED_SIZE
Depends: $DEPENDS
Conflicts: kdeconnect, kdeconnect-libs
Section: net
Priority: optional
Homepage: https://invent.kde.org/network/kdeconnect-kde
Description: KDE Connect headless backend for Deepin DDE
 This is a modified KDE Connect 25.04.2 build that provides only the
 session D-Bus backend used by the DDE desktop widget org.example.kdeconnect:
 the daemon, the CLI, and the battery, connectivity_report, ping and
 findmyphone device plugins. The Plasma applet, standalone KDE Connect app,
 KCM and other GUI frontends are intentionally not built.
EOF
chmod 644 "$ROOT/DEBIAN/control"

mkdir -p "$DIST"
DEB="$DIST/${PACKAGE}_${VERSION}_${ARCH}.deb"
dpkg-deb --root-owner-group --build "$ROOT" "$DEB"
(cd "$DIST" && sha256sum "$(basename "$DEB")" > SHA256SUMS)

echo "built: $DEB"
echo "dependencies: $DEPENDS"
