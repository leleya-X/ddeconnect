// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Layouts
import org.deepin.dtk 1.0 as D

RowLayout {
    id: root

    property var device: null
    property bool showNetwork: true

    readonly property bool hasBattery: !!device && !!device.hasBattery
    readonly property bool hasNetwork: showNetwork && !!device && !!device.hasNetwork
    readonly property bool hasInfo: hasBattery || hasNetwork
    readonly property string networkText: {
        if (!device)
            return ""
        var parts = []
        if (device.networkType)
            parts.push(device.networkType)
        if (device.signalStrength >= 0)
            parts.push(qsTr("信号 %1/4").arg(device.signalStrength))
        return parts.join(" · ")
    }

    spacing: 12

    RowLayout {
        visible: root.hasBattery
        spacing: 5

        Rectangle {
            Layout.preferredWidth: 24
            Layout.preferredHeight: 12
            Layout.alignment: Qt.AlignVCenter
            radius: 3
            color: "transparent"
            border.width: 1
            border.color: D.DTK.palette.windowText

            Rectangle {
                x: 2
                y: 2
                height: parent.height - 4
                width: Math.max(1,
                    (parent.width - 4)
                    * Math.max(0, Math.min(100, root.device ? root.device.batteryCharge : 0))
                    / 100)
                radius: 1
                color: "#2eb67d"
            }
        }

        D.Label {
            text: (root.device ? root.device.batteryCharge : 0) + "%"
            font: D.DTK.fontManager.t9
            color: D.DTK.palette.windowText
            opacity: 0.65
            textFormat: Text.PlainText
        }

        D.Label {
            visible: root.device ? root.device.batteryCharging : false
            text: qsTr("充电中")
            font: D.DTK.fontManager.t9
            color: D.DTK.palette.windowText
            opacity: 0.5
            textFormat: Text.PlainText
        }
    }

    D.Label {
        visible: root.hasNetwork
        text: root.networkText
        font: D.DTK.fontManager.t9
        color: D.DTK.palette.windowText
        opacity: 0.65
        textFormat: Text.PlainText
        elide: Text.ElideRight
        Layout.maximumWidth: 140
    }
}
