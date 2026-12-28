// SPDX-License-Identifier: MIT
import QtQuick
import org.deepin.dtk 1.0 as D

Item {
    id: root

    property string iconName: ""
    property int buttonSize: 30
    property int iconSize: 18

    signal clicked()

    implicitWidth: buttonSize
    implicitHeight: buttonSize
    opacity: enabled ? 1 : 0.35

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: D.DTK.palette.windowText
        opacity: mouseArea.pressed ? 0.18 : (mouseArea.containsMouse ? 0.11 : 0)
        visible: opacity > 0
    }

    Image {
        anchors.centerIn: parent
        source: "image://ddeconnecticon/" + root.iconName
        sourceSize.width: root.iconSize
        sourceSize.height: root.iconSize
        width: root.iconSize
        height: root.iconSize
        fillMode: Image.PreserveAspectFit
        asynchronous: false
        smooth: true
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
