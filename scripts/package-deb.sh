#!/bin/bash
# SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# Build a system .deb for ddeconnect on Deepin DDE.
set -e

REPO="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO/build}"
PACKAGE="ddeconnect"
VERSION="$(tr -d '[:space:]' < "$REPO/DDE_VERSION")"
ARCH="$(dpkg --print-architecture)"
DIST="$REPO/dist"

if [ ! -x "$BUILD_DIR/bin/ddeconnectd" ]; then
    echo "error: build first with $REPO/scripts/build-deepin.sh" >&2
    exit 1
fi

ROOT="$(mktemp -d "${TMPDIR:-/tmp}/ddeconnect-pkg.XXXXXX")"
INSTALL_LOG="$(mktemp "${TMPDIR:-/tmp}/ddeconnect-install.XXXXXX.log")"
trap 'rm -rf "$ROOT" "$INSTALL_LOG"' EXIT

DESTDIR="$ROOT" cmake --install "$BUILD_DIR" > "$INSTALL_LOG" 2>&1

# The static interface archive is only a build-time artifact for the CLI.
rm -f "$ROOT/usr/lib/x86_64-linux-gnu/libkdeconnectinterfaces.a"

DOC_DIR="$ROOT/usr/share/doc/$PACKAGE"
install -d "$DOC_DIR/licenses"
install -d "$DOC_DIR/docs"
install -m 644 "$REPO/DDE-PORT.md" "$DOC_DIR/DDE-PORT.md"
install -m 644 "$REPO/README.md" "$DOC_DIR/README.md"
install -m 644 "$REPO/docs/deepin-27-widget.png" "$DOC_DIR/docs/deepin-27-widget.png"
cp -a "$REPO/LICENSES/." "$DOC_DIR/licenses/"

cat > "$DOC_DIR/copyright" <<'EOF'
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: kdeconnect
Upstream-Contact: KDE Connect developers
Source: https://invent.kde.org/network/kdeconnect-kde
Comment: ddeconnect is a KDE Connect-compatible implementation for Deepin DDE,
 based on KDE Connect 25.04.2 plus Debian's 25.04.2-1+deb13u1 device-ID
 handshake patch. Device-protocol compatibility identifiers are retained for
 interoperability with KDE Connect devices. The DDE desktop frontend is the
 org.ddeconnect widget.
Files: *
Copyright: KDE Connect contributors
Copyright: 2026 Deepin Plugin Research Contributors
License: GPL-2.0-only or GPL-3.0-only or LicenseRef-KDE-Accepted-GPL
 The complete upstream license texts are installed in
 /usr/share/doc/ddeconnect/licenses/.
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
Conflicts: kdeconnect, kdeconnect-libs, kdeconnect-dde
Section: net
Priority: optional
Homepage: https://invent.kde.org/network/kdeconnect-kde
Description: ddeconnect for the Deepin desktop environment
 ddeconnect implements the KDE Connect device protocol for DDE while using
 its own ddeconnect product and local service identities. It is compatible
 with KDE Connect devices. This package provides the ddeconnectd daemon,
 ddeconnect-cli, the KDE Connect device plugins available in this build, and
 the org.ddeconnect desktop widget installed in /usr/share/dde-shell.
EOF
chmod 644 "$ROOT/DEBIAN/control"

mkdir -p "$DIST"
DEB="$DIST/${PACKAGE}_${VERSION}_${ARCH}.deb"
dpkg-deb --root-owner-group --build "$ROOT" "$DEB"
(cd "$DIST" && sha256sum "$(basename "$DEB")" > SHA256SUMS)

echo "built: $DEB"
echo "dependencies: $DEPENDS"
