#!/bin/bash
# SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# Install the headless KDE Connect backend for the current user (no root needed).
# This is a Deepin/DDE-specific alternative to installing the system package.
set -e

REPO="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO/build}"
PREFIX="$HOME/.local/libexec/kdeconnect-dde"
WRAPPER_DIR="$HOME/.local/bin"
SERVICE_DIR="$HOME/.local/share/dbus-1/services"
UNIT_DIR="$HOME/.config/systemd/user"

if [ ! -x "$BUILD_DIR/bin/kdeconnectd" ] || [ ! -x "$BUILD_DIR/bin/kdeconnect-cli" ]; then
    echo "error: build first with $REPO/scripts/build-deepin.sh" >&2
    exit 1
fi

export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"
export DBUS_SESSION_BUS_ADDRESS="${DBUS_SESSION_BUS_ADDRESS:-unix:path=$XDG_RUNTIME_DIR/bus}"

STAGE="$(mktemp -d "${TMPDIR:-/tmp}/kdeconnect-dde-install.XXXXXX")"
trap 'rm -rf "$STAGE"' EXIT
DESTDIR="$STAGE" cmake --install "$BUILD_DIR" > "$STAGE/install.log" 2>&1

case "$PREFIX" in
    "$HOME/.local/libexec/kdeconnect-dde") rm -rf "$PREFIX" ;;
    *)
        echo "error: refusing to use unexpected install prefix: $PREFIX" >&2
        exit 1
        ;;
esac

install -d "$PREFIX/bin" "$PREFIX/lib" "$PREFIX/plugins/kdeconnect" \
    "$PREFIX/share/knotifications6" "$PREFIX/share/icons" "$PREFIX/share/locale"
install -d "$WRAPPER_DIR" "$SERVICE_DIR" "$UNIT_DIR"

install -m 755 "$STAGE/usr/bin/kdeconnectd" "$PREFIX/bin/kdeconnectd"
install -m 755 "$STAGE/usr/bin/kdeconnect-cli" "$PREFIX/bin/kdeconnect-cli"
cp -a "$STAGE"/usr/lib/x86_64-linux-gnu/libkdeconnectcore.so.25* "$PREFIX/lib/"
install -m 755 "$STAGE"/usr/lib/x86_64-linux-gnu/qt6/plugins/kdeconnect/*.so \
    "$PREFIX/plugins/kdeconnect/"
cp -a "$STAGE/usr/share/knotifications6/." "$PREFIX/share/knotifications6/"
cp -a "$STAGE/usr/share/icons/." "$PREFIX/share/icons/"
cp -a "$STAGE/usr/share/locale/." "$PREFIX/share/locale/"

cat > "$WRAPPER_DIR/kdeconnectd-dde" <<'EOF'
#!/bin/sh
SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DATA_PREFIX=$(CDPATH= cd -- "$SELF_DIR/../libexec/kdeconnect-dde" && pwd)
if [ -z "${XDG_RUNTIME_DIR:-}" ]; then
    XDG_RUNTIME_DIR="/run/user/$(id -u)"
    export XDG_RUNTIME_DIR
fi
if [ -z "${DBUS_SESSION_BUS_ADDRESS:-}" ]; then
    DBUS_SESSION_BUS_ADDRESS="unix:path=$XDG_RUNTIME_DIR/bus"
    export DBUS_SESSION_BUS_ADDRESS
fi
export LD_LIBRARY_PATH="$DATA_PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$DATA_PREFIX/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
export XDG_DATA_DIRS="$DATA_PREFIX/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}"
exec "$DATA_PREFIX/bin/kdeconnectd" "$@"
EOF

cat > "$WRAPPER_DIR/kdeconnect-cli-dde" <<'EOF'
#!/bin/sh
SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DATA_PREFIX=$(CDPATH= cd -- "$SELF_DIR/../libexec/kdeconnect-dde" && pwd)
if [ -z "${XDG_RUNTIME_DIR:-}" ]; then
    XDG_RUNTIME_DIR="/run/user/$(id -u)"
    export XDG_RUNTIME_DIR
fi
if [ -z "${DBUS_SESSION_BUS_ADDRESS:-}" ]; then
    DBUS_SESSION_BUS_ADDRESS="unix:path=$XDG_RUNTIME_DIR/bus"
    export DBUS_SESSION_BUS_ADDRESS
fi
export LD_LIBRARY_PATH="$DATA_PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export XDG_DATA_DIRS="$DATA_PREFIX/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
exec "$DATA_PREFIX/bin/kdeconnect-cli" "$@"
EOF
chmod 755 "$WRAPPER_DIR/kdeconnectd-dde" "$WRAPPER_DIR/kdeconnect-cli-dde"

cat > "$SERVICE_DIR/org.kde.kdeconnect.service" <<EOF
[D-BUS Service]
Name=org.kde.kdeconnect
Exec=$WRAPPER_DIR/kdeconnectd-dde
EOF

cat > "$UNIT_DIR/kdeconnectd-dde.service" <<EOF
[Unit]
Description=KDE Connect daemon (Deepin DDE backend)

[Service]
Type=simple
ExecStart=$WRAPPER_DIR/kdeconnectd-dde
Restart=on-failure
RestartSec=2

[Install]
WantedBy=default.target
EOF

systemctl --user daemon-reload
systemctl --user enable kdeconnectd-dde.service >/dev/null
systemctl --user restart kdeconnectd-dde.service

echo "installed user backend in $PREFIX"
echo "daemon service: kdeconnectd-dde.service (enabled for user login)"
echo "daemon wrapper: $WRAPPER_DIR/kdeconnectd-dde"
echo "pairing CLI:     $WRAPPER_DIR/kdeconnect-cli-dde"
