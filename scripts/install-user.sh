#!/bin/bash
# SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# Install the ddeconnect backend for the current user (no root needed).
# This is a Deepin/DDE-specific alternative to installing the system package.
set -e

REPO="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO/build}"
PREFIX="$HOME/.local/libexec/ddeconnect"
WRAPPER_DIR="$HOME/.local/bin"
SERVICE_DIR="$HOME/.local/share/dbus-1/services"
UNIT_DIR="$HOME/.config/systemd/user"

if [ ! -x "$BUILD_DIR/bin/ddeconnectd" ] || [ ! -x "$BUILD_DIR/bin/ddeconnect-cli" ]; then
    echo "error: build first with $REPO/scripts/build-deepin.sh" >&2
    exit 1
fi

export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"
export DBUS_SESSION_BUS_ADDRESS="${DBUS_SESSION_BUS_ADDRESS:-unix:path=$XDG_RUNTIME_DIR/bus}"

STAGE="$(mktemp -d "${TMPDIR:-/tmp}/ddeconnect-install.XXXXXX")"
trap 'rm -rf "$STAGE"' EXIT
DESTDIR="$STAGE" cmake --install "$BUILD_DIR" > "$STAGE/install.log" 2>&1

# Remove the previous per-user kdeconnect-dde installation if it is still
# present, so that two daemons do not compete for the KDE Connect protocol.
LEGACY_PREFIX="$HOME/.local/libexec/kdeconnect-dde"
if [ -f "$UNIT_DIR/kdeconnectd-dde.service" ] ||
   [ -x "$WRAPPER_DIR/kdeconnectd-dde" ] ||
   [ -d "$LEGACY_PREFIX" ]; then
    systemctl --user disable --now kdeconnectd-dde.service >/dev/null 2>&1 || true
    rm -f "$UNIT_DIR/kdeconnectd-dde.service" \
        "$SERVICE_DIR/org.kde.kdeconnect.service" \
        "$WRAPPER_DIR/kdeconnectd-dde" \
        "$WRAPPER_DIR/kdeconnect-cli-dde"
    if [ -d "$LEGACY_PREFIX" ]; then
        rm -rf "$LEGACY_PREFIX"
    fi
    systemctl --user daemon-reload >/dev/null 2>&1 || true
fi

case "$PREFIX" in
    "$HOME/.local/libexec/ddeconnect") rm -rf "$PREFIX" ;;
    *)
        echo "error: refusing to use unexpected install prefix: $PREFIX" >&2
        exit 1
        ;;
esac

install -d "$PREFIX/bin" "$PREFIX/lib" "$PREFIX/plugins/ddeconnect" \
    "$PREFIX/share/knotifications6" "$PREFIX/share/icons" "$PREFIX/share/locale"
install -d "$WRAPPER_DIR" "$SERVICE_DIR" "$UNIT_DIR"

install -m 755 "$STAGE/usr/bin/ddeconnectd" "$PREFIX/bin/ddeconnectd"
install -m 755 "$STAGE/usr/bin/ddeconnect-cli" "$PREFIX/bin/ddeconnect-cli"
cp -a "$STAGE"/usr/lib/x86_64-linux-gnu/libddeconnectcore.so.25* "$PREFIX/lib/"
install -m 755 "$STAGE"/usr/lib/x86_64-linux-gnu/qt6/plugins/ddeconnect/*.so \
    "$PREFIX/plugins/ddeconnect/"
cp -a "$STAGE/usr/share/knotifications6/." "$PREFIX/share/knotifications6/"
cp -a "$STAGE/usr/share/icons/." "$PREFIX/share/icons/"
cp -a "$STAGE/usr/share/locale/." "$PREFIX/share/locale/"

cat > "$WRAPPER_DIR/ddeconnectd" <<'EOF'
#!/bin/sh
SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DATA_PREFIX=$(CDPATH= cd -- "$SELF_DIR/../libexec/ddeconnect" && pwd)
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
exec "$DATA_PREFIX/bin/ddeconnectd" "$@"
EOF

cat > "$WRAPPER_DIR/ddeconnect-cli" <<'EOF'
#!/bin/sh
SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
DATA_PREFIX=$(CDPATH= cd -- "$SELF_DIR/../libexec/ddeconnect" && pwd)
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
exec "$DATA_PREFIX/bin/ddeconnect-cli" "$@"
EOF
chmod 755 "$WRAPPER_DIR/ddeconnectd" "$WRAPPER_DIR/ddeconnect-cli"

cat > "$SERVICE_DIR/org.ddeconnect.service" <<EOF
[D-BUS Service]
Name=org.ddeconnect
Exec=$WRAPPER_DIR/ddeconnectd
EOF

cat > "$UNIT_DIR/ddeconnect.service" <<EOF
[Unit]
Description=ddeconnect daemon (Deepin DDE backend)

[Service]
Type=simple
ExecStart=$WRAPPER_DIR/ddeconnectd
Restart=on-failure
RestartSec=2

[Install]
WantedBy=default.target
EOF

systemctl --user daemon-reload
systemctl --user enable ddeconnect.service >/dev/null
systemctl --user restart ddeconnect.service

echo "installed user backend in $PREFIX"
echo "daemon service: ddeconnect.service (enabled for user login)"
echo "daemon wrapper: $WRAPPER_DIR/ddeconnectd"
echo "pairing CLI:     $WRAPPER_DIR/ddeconnect-cli"
