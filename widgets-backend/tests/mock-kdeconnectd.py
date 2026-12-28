#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Test-only mock of the KDE Connect session D-Bus API.

This is not a KDE Connect implementation and must only be used for UI
development. Stop a real kdeconnectd before starting it.
"""

import dbus
import dbus.mainloop.glib
import dbus.service
from gi.repository import GLib

dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
name = dbus.service.BusName("org.kde.kdeconnect", bus=bus)


class Props(dbus.service.Object):
    def __init__(self, path, properties):
        dbus.service.Object.__init__(self, name, path)
        self._properties = properties

    @dbus.service.method(
        "org.freedesktop.DBus.Properties",
        in_signature="ss",
        out_signature="v",
    )
    def Get(self, interface, prop):
        return self._properties[prop]

    @dbus.service.method(
        "org.freedesktop.DBus.Properties",
        in_signature="s",
        out_signature="a{sv}",
    )
    def GetAll(self, interface):
        return dbus.Dictionary(self._properties, signature="sv")


class Daemon(dbus.service.Object):
    def __init__(self):
        dbus.service.Object.__init__(self, name, "/modules/kdeconnect")

    @dbus.service.method(
        "org.kde.kdeconnect.daemon",
        in_signature="bb",
        out_signature="as",
    )
    def devices(self, only_reachable, only_paired):
        print("devices()", bool(only_reachable), bool(only_paired), flush=True)
        return dbus.Array(["mockphone", "mocktablet"], signature="s")


class Ping(dbus.service.Object):
    def __init__(self, path):
        dbus.service.Object.__init__(self, name, path)

    @dbus.service.method(
        "org.kde.kdeconnect.device.ping",
        in_signature="",
        out_signature="",
    )
    def sendPing(self):
        print("sendPing()", flush=True)


class FindMyPhone(dbus.service.Object):
    def __init__(self, path):
        dbus.service.Object.__init__(self, name, path)

    @dbus.service.method(
        "org.kde.kdeconnect.device.findmyphone",
        in_signature="",
        out_signature="",
    )
    def ring(self):
        print("ring()", flush=True)


Daemon()
plugin_names = dbus.Array([
    "kdeconnect_battery",
    "kdeconnect_connectivity_report",
    "kdeconnect_ping",
    "kdeconnect_findmyphone",
], signature="s")

phone = "/modules/kdeconnect/devices/mockphone"
tablet = "/modules/kdeconnect/devices/mocktablet"

Props(phone, {
    "name": "Pixel 9",
    "isReachable": True,
    "isPaired": True,
    "type": "phone",
    "supportedPlugins": plugin_names,
    "activeProviderNames": dbus.Array(["LAN"], signature="s"),
})
Props(phone + "/battery", {
    "charge": dbus.Int32(76),
    "isCharging": True,
    "hasBattery": True,
    "iconName": "battery-good-symbolic",
})
Props(phone + "/connectivity_report", {
    "cellularNetworkType": "5G",
    "cellularNetworkStrength": dbus.Int32(3),
    "iconName": "network-mobile-100-5g",
})
Ping(phone + "/ping")
FindMyPhone(phone + "/findmyphone")

Props(tablet, {
    "name": "Galaxy Tab",
    "isReachable": False,
    "isPaired": True,
    "type": "tablet",
    "supportedPlugins": plugin_names,
    "activeProviderNames": dbus.Array([], signature="s"),
})
Ping(tablet + "/ping")
FindMyPhone(tablet + "/findmyphone")

print("mock KDE Connect ready", flush=True)
GLib.MainLoop().run()
