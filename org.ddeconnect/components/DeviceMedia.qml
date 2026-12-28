// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Layouts
import org.deepin.dtk 1.0 as D

ColumnLayout {
    id: root

    property var device: null
    property var backend: null

    readonly property var media: (device && device.mprisRemote) ? device.mprisRemote : ({})
    readonly property bool hasMedia: {
        var current = root.media
        if (!current)
            return false
        return !!(current.title
            || (current.playerList && current.playerList.length > 0))
    }
    readonly property bool canControl: !!device && !!device.reachable && !!backend

    spacing: 4

    RowLayout {
        visible: root.hasMedia
        Layout.fillWidth: true
        spacing: 10

        Item {
            Layout.preferredWidth: 48
            Layout.preferredHeight: 48
            Layout.alignment: Qt.AlignVCenter

            Rectangle {
                anchors.fill: parent
                radius: 8
                color: D.DTK.palette.windowText
                opacity: 0.10
            }

            Image {
                anchors.centerIn: parent
                source: "image://ddeconnecticon/audio-x-generic"
                sourceSize.width: 26
                sourceSize.height: 26
                width: 26
                height: 26
                fillMode: Image.PreserveAspectFit
                asynchronous: false
                smooth: true
                opacity: 0.85
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.alignment: Qt.AlignVCenter
            spacing: 2

            D.Label {
                text: root.media.title ? root.media.title : qsTr("未知曲目")
                font: D.DTK.fontManager.t8
                color: D.DTK.palette.windowText
                textFormat: Text.PlainText
                elide: Text.ElideRight
                Layout.fillWidth: true
                Layout.minimumWidth: 0
            }

            D.Label {
                visible: text.length > 0
                text: {
                    var parts = []
                    if (root.media.artist)
                        parts.push(root.media.artist)
                    if (root.media.album)
                        parts.push(root.media.album)
                    return parts.join(" · ")
                }
                font: D.DTK.fontManager.t9
                color: D.DTK.palette.windowText
                opacity: 0.6
                textFormat: Text.PlainText
                elide: Text.ElideRight
                Layout.fillWidth: true
                Layout.minimumWidth: 0
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignVCenter
            spacing: 2

            IconActionButton {
                iconName: "media-skip-backward"
                buttonSize: 28
                iconSize: 16
                enabled: root.canControl
                onClicked: {
                    if (root.backend && root.device)
                        root.backend.remoteMediaAction(root.device.deviceId, "Previous")
                }
            }

            IconActionButton {
                iconName: root.media.isPlaying
                    ? "media-playback-pause"
                    : "media-playback-start"
                buttonSize: 38
                iconSize: 21
                enabled: root.canControl
                onClicked: {
                    if (root.backend && root.device)
                        root.backend.remoteMediaAction(root.device.deviceId, "PlayPause")
                }
            }

            IconActionButton {
                iconName: "media-skip-forward"
                buttonSize: 28
                iconSize: 16
                enabled: root.canControl
                onClicked: {
                    if (root.backend && root.device)
                        root.backend.remoteMediaAction(root.device.deviceId, "Next")
                }
            }
        }
    }

    RowLayout {
        visible: !root.hasMedia
        Layout.fillWidth: true
        Layout.preferredHeight: 34
        spacing: 12

        Image {
            source: "image://ddeconnecticon/audio-x-generic"
            sourceSize.width: 18
            sourceSize.height: 18
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
            Layout.alignment: Qt.AlignVCenter
            fillMode: Image.PreserveAspectFit
            asynchronous: false
            smooth: true
            opacity: 0.45
        }

        D.Label {
            text: qsTr("无媒体播放")
            font: D.DTK.fontManager.t9
            color: D.DTK.palette.windowText
            opacity: 0.55
            textFormat: Text.PlainText
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
        }
    }
}
