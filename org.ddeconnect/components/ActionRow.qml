// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Layouts
import org.deepin.dtk 1.0 as D

Item {
    id: root

    property string iconName: ""
    property string label: ""
    property string detail: ""
    property bool showChevron: false
    property bool interactive: true

    signal clicked()

    implicitHeight: 38
    implicitWidth: 300
    opacity: interactive ? 1 : 0.45

    Rectangle {
        anchors.fill: parent
        radius: 8
        color: D.DTK.palette.windowText
        opacity: mouseArea.pressed ? 0.16 : (mouseArea.containsMouse ? 0.09 : 0)
        visible: opacity > 0
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 8
        spacing: 12

        Image {
            source: "image://ddeconnecticon/" + root.iconName
            sourceSize.width: 20
            sourceSize.height: 20
            Layout.preferredWidth: 20
            Layout.preferredHeight: 20
            Layout.alignment: Qt.AlignVCenter
            fillMode: Image.PreserveAspectFit
            asynchronous: false
            smooth: true
        }

        D.Label {
            text: root.label
            font: D.DTK.fontManager.t8
            color: D.DTK.palette.windowText
            textFormat: Text.PlainText
            elide: Text.ElideRight
            Layout.fillWidth: true
            Layout.minimumWidth: 0
        }

        D.Label {
            visible: root.detail.length > 0
            text: root.detail
            font: D.DTK.fontManager.t9
            color: D.DTK.palette.windowText
            opacity: 0.55
            textFormat: Text.PlainText
            elide: Text.ElideRight
            Layout.maximumWidth: 150
        }

        Image {
            visible: root.showChevron
            source: "image://ddeconnecticon/go-next"
            sourceSize.width: 14
            sourceSize.height: 14
            Layout.preferredWidth: 14
            Layout.preferredHeight: 14
            Layout.alignment: Qt.AlignVCenter
            fillMode: Image.PreserveAspectFit
            asynchronous: false
            smooth: true
            opacity: 0.55
        }
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        enabled: root.interactive
        onClicked: root.clicked()
    }
}
