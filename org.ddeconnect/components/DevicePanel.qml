// SPDX-License-Identifier: MIT
import QtQuick
import QtQuick.Layouts
import org.deepin.dtk as D

Rectangle {
    id: root

    property var device: null
    property bool expanded: false
    property bool showNetwork: true
    property var backend: null

    signal headerClicked()
    signal shareFileRequested()
    signal shareTextRequested()
    signal shareLinkRequested()
    signal remoteInputRequested()
    signal multimediaRequested()
    signal notificationsRequested()
    signal volumeRequested()
    signal presentationRequested()

    readonly property bool reachable: !!device && !!device.reachable
    readonly property bool mediaSupported: !!device && !!device.supportedPlugins
        && device.supportedPlugins.indexOf("kdeconnect_mprisremote") !== -1

    readonly property var actions: {
        var current = root.device
        if (!current)
            return []

        function has(plugin) {
            return current.supportedPlugins
                && current.supportedPlugins.indexOf(plugin) !== -1
        }

        var result = []
        if (has("kdeconnect_mprisremote")) {
            result.push({
                key: "multimedia",
                label: qsTr("多媒体控制"),
                iconName: "media-playback-start",
                action: "multimedia"
            })
        }
        if (has("kdeconnect_notifications")) {
            result.push({
                key: "notifications",
                label: qsTr("通知"),
                iconName: "bell",
                action: "notifications"
            })
        }
        if (current.remoteInputAvailable) {
            result.push({
                key: "remoteInput",
                label: qsTr("远程输入"),
                detail: current.remoteInputActive ? "" : qsTr("设备端未开启"),
                iconName: "input-keyboard",
                action: "remoteInput"
            })
        }
        if (current.remoteCommands) {
            for (var i = 0; i < current.remoteCommands.length; ++i) {
                var command = current.remoteCommands[i]
                result.push({
                    key: "command-" + command.key,
                    label: (command.name && command.name.length > 0)
                        ? command.name : command.key,
                    iconName: "system-run",
                    action: "command",
                    commandKey: command.key
                })
            }
        }
        if ((has("kdeconnect_remotekeyboard") || has("kdeconnect_remotecontrol"))
                && current.type !== "phone" && current.type !== "tablet") {
            result.push({
                key: "presentation",
                label: qsTr("演示遥控"),
                iconName: "view-presentation",
                action: "presentation"
            })
        }
        if (has("kdeconnect_remotesystemvolume")) {
            result.push({
                key: "volume",
                label: qsTr("音量控制"),
                iconName: "audio-volume-high",
                action: "volume"
            })
        }
        if (has("kdeconnect_lockdevice") && current.lockSupported) {
            result.push({
                key: "lock",
                label: current.isLocked ? qsTr("解锁设备") : qsTr("锁定设备"),
                iconName: "lock",
                action: "lock"
            })
        }
        if (has("kdeconnect_findmyphone")) {
            result.push({
                key: "ring",
                label: qsTr("查找此设备"),
                iconName: "find",
                action: "ring"
            })
        }
        if (has("kdeconnect_clipboard")) {
            result.push({
                key: "clipboard",
                label: qsTr("发送剪贴板"),
                iconName: "edit-paste",
                action: "clipboard"
            })
        }
        if (has("kdeconnect_share")) {
            result.push({
                key: "shareFile",
                label: qsTr("分享文件"),
                iconName: "document-send",
                action: "shareFile"
            })
            result.push({
                key: "shareText",
                label: qsTr("分享文本"),
                iconName: "edit-copy",
                action: "shareText"
            })
            result.push({
                key: "shareLink",
                label: qsTr("分享链接"),
                iconName: "web-browser",
                action: "shareLink"
            })
        }
        if (has("kdeconnect_sftp")) {
            result.push({
                key: "files",
                label: qsTr("浏览文件"),
                iconName: "folder-remote",
                action: "files"
            })
        }
        if (has("kdeconnect_virtualmonitor")) {
            result.push({
                key: "virtualmonitor",
                label: qsTr("使用设备作为外接监视器"),
                iconName: "computer",
                action: "virtualmonitor"
            })
        }
        if (has("kdeconnect_sms")) {
            result.push({
                key: "sms",
                label: qsTr("短信"),
                iconName: "mail-message-new",
                action: "sms"
            })
        }
        if (has("kdeconnect_ping")) {
            result.push({
                key: "ping",
                label: qsTr("Ping"),
                iconName: "dialog-information",
                action: "ping"
            })
        }
        return result
    }

    radius: 12
    color: "transparent"
    implicitHeight: contentLayout.implicitHeight
    height: contentLayout.implicitHeight

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: D.DTK.palette.windowText
        opacity: root.reachable ? 0.06 : 0.04
    }

    ColumnLayout {
        id: contentLayout
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        spacing: 0

        Item {
            id: headerItem
            Layout.fillWidth: true
            Layout.preferredHeight: 76

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 36
                    Layout.preferredHeight: 36
                    Layout.alignment: Qt.AlignVCenter
                    radius: 18
                    color: root.reachable ? "#3b82f6" : "#9aa0a6"

                    D.Label {
                        anchors.centerIn: parent
                        text: (root.device && root.device.name
                            ? root.device.name.charAt(0).toUpperCase() : "?")
                        color: "white"
                        font: D.DTK.fontManager.t7
                        textFormat: Text.PlainText
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 3

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        D.Label {
                            text: root.device ? root.device.name : ""
                            font: D.DTK.fontManager.t7
                            color: D.DTK.palette.windowText
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                        }

                        Rectangle {
                            Layout.preferredWidth: 8
                            Layout.preferredHeight: 8
                            Layout.alignment: Qt.AlignVCenter
                            radius: 4
                            color: root.reachable ? "#2eb67d" : "#9aa0a6"
                        }

                        D.Label {
                            text: root.reachable ? qsTr("在线") : qsTr("离线")
                            font: D.DTK.fontManager.t9
                            color: D.DTK.palette.windowText
                            opacity: 0.62
                            textFormat: Text.PlainText
                            Layout.alignment: Qt.AlignVCenter
                        }
                    }

                    DeviceStatus {
                        visible: !!root.device
                            && (!!root.device.hasBattery
                                || (root.showNetwork && !!root.device.hasNetwork))
                        device: root.device
                        showNetwork: root.showNetwork
                        Layout.fillWidth: true
                    }
                }

                Image {
                    source: "image://ddeconnecticon/go-next"
                    sourceSize.width: 16
                    sourceSize.height: 16
                    Layout.preferredWidth: 16
                    Layout.preferredHeight: 16
                    Layout.alignment: Qt.AlignVCenter
                    fillMode: Image.PreserveAspectFit
                    asynchronous: false
                    smooth: true
                    opacity: 0.45
                    rotation: root.expanded ? 90 : 0

                    Behavior on rotation {
                        NumberAnimation { duration: 120 }
                    }
                }
            }

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.headerClicked()
            }
        }

        Rectangle {
            visible: root.expanded
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            color: D.DTK.palette.windowText
            opacity: 0.12
        }

        ColumnLayout {
            visible: root.expanded
            Layout.fillWidth: true
            Layout.leftMargin: 4
            Layout.rightMargin: 4
            Layout.bottomMargin: 8
            spacing: 2

            Repeater {
                model: root.actions

                delegate: ActionRow {
                    Layout.fillWidth: true
                    iconName: modelData.iconName
                    label: modelData.label
                    detail: modelData.detail || ""
                    interactive: root.reachable
                    onClicked: root.performAction(modelData)
                }
            }

            DeviceMedia {
                visible: root.mediaSupported
                Layout.fillWidth: true
                Layout.topMargin: 4
                Layout.leftMargin: 6
                Layout.rightMargin: 6
                device: root.device
                backend: root.backend
            }

            D.Label {
                visible: root.actions.length === 0 && !root.mediaSupported
                text: qsTr("此设备没有可用操作")
                font: D.DTK.fontManager.t9
                color: D.DTK.palette.windowText
                opacity: 0.55
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
                Layout.topMargin: 10
                Layout.bottomMargin: 10
            }
        }
    }

    Timer {
        interval: 7000
        running: root.expanded && root.mediaSupported && root.reachable
        repeat: true
        onTriggered: {
            if (root.backend && root.device)
                root.backend.requestRemoteMedia(root.device.deviceId)
        }
    }

    onExpandedChanged: {
        if (root.expanded && root.mediaSupported && root.reachable
                && root.backend && root.device)
            root.backend.requestRemoteMedia(root.device.deviceId)
    }

    function performAction(action) {
        if (!root.reachable || !action || !root.device || !root.backend)
            return
        var deviceId = root.device.deviceId
        var deviceName = root.device.name || ""
        switch (action.action) {
        case "multimedia":
            root.multimediaRequested()
            break
        case "notifications":
            root.notificationsRequested()
            break
        case "lock":
            root.backend.setLocked(deviceId, !root.device.isLocked)
            break
        case "presentation":
            root.presentationRequested()
            break
        case "volume":
            root.volumeRequested()
            break
        case "virtualmonitor":
            root.backend.requestVirtualMonitor(deviceId)
            break
        case "sms":
            root.backend.launchSms(deviceId)
            break
        case "ping":
            root.backend.ping(deviceId, deviceName)
            break
        case "ring":
            root.backend.ring(deviceId, deviceName)
            break
        case "shareFile":
            root.shareFileRequested()
            break
        case "shareText":
            root.shareTextRequested()
            break
        case "shareLink":
            root.shareLinkRequested()
            break
        case "clipboard":
            root.backend.sendClipboard(deviceId)
            break
        case "files":
            root.backend.browseFiles(deviceId)
            break
        case "command":
            root.backend.triggerRemoteCommand(deviceId, action.commandKey)
            break
        case "remoteInput":
            root.remoteInputRequested()
            break
        }
    }
}
