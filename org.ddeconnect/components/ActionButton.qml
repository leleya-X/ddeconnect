// SPDX-License-Identifier: MIT
import QtQuick
import org.deepin.dtk 1.0 as D

Rectangle {
    id: root

    property string label: ""
    signal clicked()

    implicitWidth: labelText.implicitWidth + 20
    implicitHeight: 26
    radius: height / 2
    color: "transparent"

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: D.DTK.palette.windowText
        opacity: mouseArea.pressed ? 0.18 : (mouseArea.containsMouse ? 0.13 : 0.08)
    }

    D.Label {
        id: labelText
        anchors.centerIn: parent
        text: root.label
        font: D.DTK.fontManager.t9
        color: D.DTK.palette.windowText
        textFormat: Text.PlainText
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
