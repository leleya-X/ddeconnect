#!/bin/bash
# SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
# Remove the per-user ddeconnect backend installed by install-user.sh.
set -e

PREFIX="$HOME/.local/libexec/ddeconnect"
WRAPPER_DIR="$HOME/.local/bin"
SERVICE_DIR="$HOME/.local/share/dbus-1/services"
UNIT_DIR="$HOME/.config/systemd/user"

export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"
export DBUS_SESSION_BUS_ADDRESS="${DBUS_SESSION_BUS_ADDRESS:-unix:path=$XDG_RUNTIME_DIR/bus}"

if command -v systemctl >/dev/null 2>&1; then
    systemctl --user disable --now ddeconnect.service >/dev/null 2>&1 || true
fi

rm -f "$UNIT_DIR/ddeconnect.service"
rm -f "$SERVICE_DIR/org.ddeconnect.service"
rm -f "$WRAPPER_DIR/ddeconnectd" "$WRAPPER_DIR/ddeconnect-cli"

case "$PREFIX" in
    "$HOME/.local/libexec/ddeconnect") rm -rf "$PREFIX" ;;
    *)
        echo "error: refusing to remove unexpected prefix: $PREFIX" >&2
        exit 1
        ;;
esac

if command -v systemctl >/dev/null 2>&1; then
    systemctl --user daemon-reload
fi
echo "removed per-user ddeconnect backend"
