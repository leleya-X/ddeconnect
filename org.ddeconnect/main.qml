// SPDX-License-Identifier: MIT
// DDE 桌面小组件：ddeconnect 设备状态与设备操作
import QtQuick
import QtQuick.Layouts
import QtQuick.Window

import org.deepin.ds
import org.deepin.dtk as D
import "backend"
import "components"

WidgetWindow {
    id: root
    objectName: "kdeConnectWidget"
    width: 400
    height: 300
    // 交互型小组件：需要点击设备条目，因此不能使用 WindowTransparentForInput。
    flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus

    readonly property color primaryTextColor: D.DTK.palette.windowText
    readonly property color accentColor: "#3b82f6"
    readonly property color onlineColor: "#2eb67d"
    readonly property color offlineColor: "#9aa0a6"

    // 标准组件设置（由管理器读取 settings.json 后写入实例状态文件的 config 字段）
    property bool showOffline: true
    property bool showNetwork: true
    property string toastText: ""
    property bool toastSuccess: true

    // 当前在设备列表中原地展开的设备；空字符串表示全部折叠。
    property string selectedDeviceId: ""

    // 管理器为每个实例传入独立状态文件：
    //   dde-plugin-manager-instance=file:///.../<uuid>.json
    // 没有该参数时保持隐藏，不读取任何文件。
    readonly property string instancePrefix: "dde-plugin-manager-instance="
    readonly property string stateUrl: {
        var args = Qt.application.arguments
        for (var i = 0; i < args.length; ++i) {
            if (args[i].indexOf(instancePrefix) === 0)
                return args[i].substring(instancePrefix.length)
        }
        return ""
    }
    property bool hostManaged: false
    property var hostState: ({})
    readonly property bool managerManaged: hostManaged || stateUrl.length > 0
    visible: managerManaged
    property real posX: -1
    property real posY: -1
    readonly property bool hasPlacement: posX >= 0 && posY >= 0

    DdeConnectBridge {
        id: bridge
        active: root.managerManaged
        onActionMessage: (message, success) => root.showToast(message, success)
    }

    readonly property var visibleDevices: {
        var result = []
        for (var i = 0; i < bridge.devices.length; ++i) {
            var device = bridge.devices[i]
            if (root.showOffline || device.reachable)
                result.push(device)
        }
        return result
    }

    readonly property int onlineCount: {
        var count = 0
        for (var i = 0; i < bridge.devices.length; ++i) {
            if (bridge.devices[i].reachable)
                ++count
        }
        return count
    }

    readonly property string emptyTitle: {
        if (!bridge.ready)
            return qsTr("正在查找 ddeconnect…")
        if (!bridge.available)
            return qsTr("ddeconnect 未运行")
        if (bridge.devices.length === 0)
            return qsTr("还没有配对的设备")
        if (visibleDevices.length === 0)
            return qsTr("已配对设备当前离线")
        return ""
    }

    readonly property string emptyHint: {
        if (!bridge.ready)
            return qsTr("正在连接 ddeconnect 的 D-Bus 服务")
        if (!bridge.available)
            return qsTr("请先安装并启动 ddeconnect")
        if (bridge.devices.length === 0)
            return qsTr("在 ddeconnect 中配对手机或平板后会自动显示")
        if (visibleDevices.length === 0)
            return qsTr("在组件配置中开启“显示离线设备”即可查看")
        return ""
    }

    readonly property var selectedDevice: {
        for (var i = 0; i < bridge.devices.length; ++i) {
            if (bridge.devices[i].deviceId === root.selectedDeviceId)
                return bridge.devices[i]
        }
        return null
    }

    readonly property bool selectedReachable: !!selectedDevice && !!selectedDevice.reachable

    Connections {
        target: bridge
        function onDevicesChanged() {
            if (root.selectedDeviceId.length > 0
                    && !root.deviceExists(root.selectedDeviceId)) {
                root.selectedDeviceId = ""
            }
        }
    }

    function deviceExists(deviceId) {
        for (var i = 0; i < bridge.devices.length; ++i) {
            if (bridge.devices[i].deviceId === deviceId)
                return true
        }
        return false
    }

    function readPlacement() {
        if (hostManaged)
            return hostState
        if (stateUrl.length === 0)
            return null
        var xhr = new XMLHttpRequest()
        try {
            xhr.open("GET", root.stateUrl, false)
            xhr.send()
            if (xhr.status === 200)
                return JSON.parse(xhr.responseText)
        } catch (e) { }
        return null
    }

    function loadPlacement() {
        var p = readPlacement()
        if (!p)
            return
        var w = root.width
        var h = root.height
        if (typeof p.width === "number" && p.width > 0)
            w = Math.round(p.width)
        if (typeof p.height === "number" && p.height > 0)
            h = Math.round(p.height)
        if (w !== root.width)
            root.width = w
        if (h !== root.height)
            root.height = h
        if (typeof p.x === "number" && typeof p.y === "number") {
            var nx = Math.max(0, Math.round(p.x - w / 2))
            var ny = Math.max(0, Math.round(p.y - h / 2))
            if (nx !== posX) posX = nx
            if (ny !== posY) posY = ny
        }
        var config = p.config && p.config.ddeconnect ? p.config.ddeconnect : null
        if (config && config.display) {
            var display = config.display
            if (typeof display.showOffline === "boolean")
                root.showOffline = display.showOffline
            if (typeof display.showNetwork === "boolean")
                root.showNetwork = display.showNetwork
        }
    }

    function showToast(message, success) {
        root.toastText = message
        root.toastSuccess = success
        toast.opacity = 1
        toastTimer.restart()
    }

    function toggleDevice(deviceId) {
        root.selectedDeviceId = root.selectedDeviceId === deviceId ? "" : deviceId
    }

    function openShareFileDialog() {
        if (!root.selectedDevice || !root.selectedReachable)
            return
        bridge.chooseAndShareFiles(root.selectedDevice.deviceId)
    }

    function openShareInput(mode) {
        if (!root.selectedDevice || !root.selectedReachable)
            return
        shareInputWindow.openFor(mode, root.selectedDevice.deviceId, root.selectedDevice.name)
    }

    function openRemoteInput() {
        if (!root.selectedDevice || !root.selectedReachable)
            return
        remoteInputWindow.openFor(root.selectedDevice.deviceId, root.selectedDevice.name,
                                  root.selectedDevice.remoteInputActive)
    }

    function openMultimediaWindow() {
        if (!root.selectedDevice || !root.selectedReachable)
            return
        bridge.requestRemoteMedia(root.selectedDevice.deviceId)
        multimediaWindow.visible = true
        multimediaWindow.requestActivate()
    }

    function openNotificationsWindow() {
        if (!root.selectedDevice || !root.selectedReachable)
            return
        notificationsWindow.visible = true
        notificationsWindow.requestActivate()
    }

    function openVolumeWindow() {
        if (!root.selectedDevice || !root.selectedReachable)
            return
        volumeWindow.visible = true
        volumeWindow.requestActivate()
    }

    function openPresentationWindow() {
        if (!root.selectedDevice || !root.selectedReachable)
            return
        presentationWindow.visible = true
        presentationWindow.requestActivate()
    }

    function formatMediaTime(milliseconds) {
        var total = Math.max(0, Math.round((milliseconds || 0) / 1000))
        var hours = Math.floor(total / 3600)
        var minutes = Math.floor((total % 3600) / 60)
        var seconds = total % 60
        function pad(value) { return value < 10 ? "0" + value : "" + value }
        if (hours > 0)
            return pad(hours) + ":" + pad(minutes) + ":" + pad(seconds)
        return pad(minutes) + ":" + pad(seconds)
    }

    // 交互型插件放在 LayerButtom，位于桌面图标/壁纸之上、普通应用窗口之下。
    DLayerShellWindow.anchors: hasPlacement
        ? (DLayerShellWindow.AnchorTop | DLayerShellWindow.AnchorLeft)
        : (DLayerShellWindow.AnchorBottom | DLayerShellWindow.AnchorLeft)
    DLayerShellWindow.layer: DLayerShellWindow.LayerButtom
    DLayerShellWindow.topMargin: hasPlacement ? posY : 0
    DLayerShellWindow.bottomMargin: hasPlacement ? 0 : 96
    DLayerShellWindow.leftMargin: hasPlacement ? posX : 40
    DLayerShellWindow.keyboardInteractivity:
        DLayerShellWindow.KeyboardInteractivityNone

    Timer {
        interval: 30
        running: root.managerManaged
        repeat: true
        onTriggered: root.loadPlacement()
    }

    Component.onCompleted: {
        if (root.managerManaged)
            loadPlacement()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            D.Label {
                objectName: "titleLabel"
                text: qsTr("ddeconnect")
                font: D.DTK.fontManager.t4
                color: root.primaryTextColor
                textFormat: Text.PlainText
                elide: Text.ElideRight
                Layout.fillWidth: true
                Layout.minimumWidth: 0
            }

            D.Label {
                text: qsTr("%1 台在线").arg(root.onlineCount)
                font: D.DTK.fontManager.t9
                color: root.primaryTextColor
                opacity: 0.55
                textFormat: Text.PlainText
                visible: bridge.available && bridge.devices.length > 0
                Layout.alignment: Qt.AlignVCenter
            }
        }

        D.ListView {
            id: deviceList
            objectName: "deviceList"
            visible: root.visibleDevices.length > 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: root.visibleDevices
            boundsBehavior: Flickable.StopAtBounds

            delegate: DevicePanel {
                required property var modelData
                width: ListView.view.width
                device: modelData
                expanded: root.selectedDeviceId === modelData.deviceId
                showNetwork: root.showNetwork
                backend: bridge
                onHeaderClicked: root.toggleDevice(modelData.deviceId)
                onShareFileRequested: root.openShareFileDialog()
                onShareTextRequested: root.openShareInput("text")
                onShareLinkRequested: root.openShareInput("link")
                onRemoteInputRequested: root.openRemoteInput()
                onMultimediaRequested: root.openMultimediaWindow()
                onNotificationsRequested: root.openNotificationsWindow()
                onVolumeRequested: root.openVolumeWindow()
                onPresentationRequested: root.openPresentationWindow()
            }
        }

        ColumnLayout {
            visible: root.visibleDevices.length === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 6

            Item { Layout.fillHeight: true }

            D.Label {
                objectName: "emptyTitle"
                text: root.emptyTitle
                font: D.DTK.fontManager.t6
                color: root.primaryTextColor
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            D.Label {
                text: root.emptyHint
                visible: text.length > 0
                font: D.DTK.fontManager.t9
                color: root.primaryTextColor
                opacity: 0.55
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            Item { Layout.fillHeight: true }
        }
    }

    // ---- 分享文本/链接输入窗口 ----
    D.DialogWindow {
        id: shareInputWindow
        width: 400
        height: 260
        minimumWidth: 340
        minimumHeight: 220
        D.DWindow.windowRadius: D.DTK.platformTheme.windowRadius
        visible: false
        title: shareInputWindow.mode === "link"
            ? qsTr("分享链接 — %1").arg(shareInputWindow.deviceName)
            : qsTr("分享文本 — %1").arg(shareInputWindow.deviceName)
        x: Math.round((Screen.desktopAvailableWidth - width) / 2)
        y: Math.round((Screen.desktopAvailableHeight - height) / 2)

        property string mode: "text"
        property string deviceId: ""
        property string deviceName: ""

        function openFor(mode, deviceId, deviceName) {
            shareInputWindow.mode = mode
            shareInputWindow.deviceId = deviceId
            shareInputWindow.deviceName = deviceName
            shareInputField.text = ""
            shareInputWindow.visible = true
            shareInputWindow.requestActivate()
            Qt.callLater(function() { shareInputField.forceActiveFocus() })
        }

        function submit() {
            var text = shareInputField.text
            if (text.trim().length === 0)
                return
            if (shareInputWindow.mode === "link")
                bridge.shareUrl(shareInputWindow.deviceId, text.trim())
            else
                bridge.shareText(shareInputWindow.deviceId, text)
            shareInputWindow.visible = false
        }

        onVisibleChanged: {
            if (visible) {
                requestActivate()
                Qt.callLater(function() { shareInputField.forceActiveFocus() })
            }
        }
        onActiveChanged: {
            if (active)
                shareInputField.forceActiveFocus()
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 10

            D.Label {
                text: shareInputWindow.mode === "link"
                    ? qsTr("输入要分享到 %1 的链接").arg(shareInputWindow.deviceName)
                    : qsTr("输入要分享到 %1 的文本").arg(shareInputWindow.deviceName)
                font: D.DTK.fontManager.t9
                color: D.DTK.palette.windowText
                opacity: 0.7
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            D.TextArea {
                id: shareInputField
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 60
                font: D.DTK.fontManager.t8
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                selectByMouse: true
                focus: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Item { Layout.fillWidth: true }

                ActionButton {
                    label: qsTr("取消")
                    onClicked: shareInputWindow.visible = false
                }

                ActionButton {
                    label: qsTr("发送")
                    onClicked: shareInputWindow.submit()
                }
            }
        }
    }

    // ---- 远程键盘输入窗口 ----
    D.DialogWindow {
        id: remoteInputWindow
        width: 440
        height: 300
        minimumWidth: 360
        minimumHeight: 240
        D.DWindow.windowRadius: D.DTK.platformTheme.windowRadius
        visible: false
        title: qsTr("远程输入 — %1").arg(remoteInputWindow.deviceName)
        x: Math.round((Screen.desktopAvailableWidth - width) / 2)
        y: Math.round((Screen.desktopAvailableHeight - height) / 2)

        property string deviceId: ""
        property string deviceName: ""
        property bool remoteInputActive: false

        function openFor(deviceId, deviceName, active) {
            remoteInputWindow.deviceId = deviceId
            remoteInputWindow.deviceName = deviceName
            remoteInputWindow.remoteInputActive = active
            remoteInputWindow.visible = true
            remoteInputWindow.requestActivate()
            Qt.callLater(function() { keyArea.forceActiveFocus() })
        }

        onVisibleChanged: {
            if (visible) {
                requestActivate()
                Qt.callLater(function() { keyArea.forceActiveFocus() })
            }
        }
        onActiveChanged: {
            if (active)
                keyArea.forceActiveFocus()
        }

        Item {
            id: keyArea
            anchors.fill: parent
            focus: true

            Keys.onPressed: function(event) {
                if (remoteInputWindow.deviceId.length === 0) {
                    event.accepted = true
                    return
                }

                // 纯修饰键不单独发送；后续按键会把当前修饰状态一起带给设备。
                var modifierKeys = [
                    Qt.Key_Shift, Qt.Key_Control, Qt.Key_Alt, Qt.Key_Meta,
                    Qt.Key_AltGr, Qt.Key_Super_L, Qt.Key_Super_R
                ]
                if (modifierKeys.indexOf(event.key) !== -1) {
                    event.accepted = true
                    return
                }

                bridge.sendRemoteKey(remoteInputWindow.deviceId, event.key,
                                     event.modifiers, event.text)
                event.accepted = true
            }

            Rectangle {
                anchors.fill: parent
                color: D.DTK.palette.windowText
                opacity: 0.03
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 10

                D.Label {
                    text: qsTr("远程输入")
                    font: D.DTK.fontManager.t6
                    color: D.DTK.palette.windowText
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                }

                D.Label {
                    text: remoteInputWindow.remoteInputActive
                        ? qsTr("按键会发送到 %1。点击此窗口后直接输入。").arg(remoteInputWindow.deviceName)
                        : qsTr("%1 的远程输入未开启。请先在设备上开启远程输入。").arg(remoteInputWindow.deviceName)
                    font: D.DTK.fontManager.t9
                    color: D.DTK.palette.windowText
                    opacity: 0.72
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }

                Item { Layout.fillHeight: true }

                D.Label {
                    text: qsTr("键盘事件将实时发送；使用窗口标题栏关闭此窗口。")
                    font: D.DTK.fontManager.t9
                    color: D.DTK.palette.windowText
                    opacity: 0.45
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: keyArea.forceActiveFocus()
            }
        }
    }

    // ---- 多媒体控制窗口 ----
    D.DialogWindow {
        id: multimediaWindow
        width: 430
        height: 390
        minimumWidth: 380
        minimumHeight: 330
        D.DWindow.windowRadius: D.DTK.platformTheme.windowRadius
        visible: false
        title: root.selectedDevice
            ? qsTr("多媒体控制 — %1").arg(root.selectedDevice.name)
            : qsTr("多媒体控制")
        readonly property var media: root.selectedDevice && root.selectedDevice.mprisRemote
            ? root.selectedDevice.mprisRemote : ({})

        onVisibleChanged: {
            if (visible) {
                requestActivate()
                if (root.selectedDevice)
                    bridge.requestRemoteMedia(root.selectedDevice.deviceId)
            }
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 10

            D.ComboBox {
                Layout.fillWidth: true
                model: multimediaWindow.media.playerList || []
                currentIndex: {
                    var list = multimediaWindow.media.playerList || []
                    var index = list.indexOf(multimediaWindow.media.player || "")
                    return index >= 0 ? index : 0
                }
                onActivated: {
                    if (root.selectedDevice)
                        bridge.setRemoteMediaPlayer(root.selectedDevice.deviceId, currentText)
                }
            }

            D.Label {
                text: multimediaWindow.media.title || qsTr("未知曲目")
                font: D.DTK.fontManager.t6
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
                    if (multimediaWindow.media.artist)
                        parts.push(multimediaWindow.media.artist)
                    if (multimediaWindow.media.album)
                        parts.push(multimediaWindow.media.album)
                    return parts.join(" · ")
                }
                font: D.DTK.fontManager.t9
                color: D.DTK.palette.windowText
                opacity: 0.62
                textFormat: Text.PlainText
                elide: Text.ElideRight
                Layout.fillWidth: true
                Layout.minimumWidth: 0
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 14

                IconActionButton {
                    iconName: "media-skip-backward"
                    buttonSize: 34
                    iconSize: 20
                    enabled: root.selectedReachable
                    onClicked: if (root.selectedDevice)
                        bridge.remoteMediaAction(root.selectedDevice.deviceId, "Previous")
                }

                IconActionButton {
                    iconName: multimediaWindow.media.isPlaying
                        ? "media-playback-pause" : "media-playback-start"
                    buttonSize: 46
                    iconSize: 26
                    enabled: root.selectedReachable
                    onClicked: if (root.selectedDevice)
                        bridge.remoteMediaAction(root.selectedDevice.deviceId, "PlayPause")
                }

                IconActionButton {
                    iconName: "media-skip-forward"
                    buttonSize: 34
                    iconSize: 20
                    enabled: root.selectedReachable
                    onClicked: if (root.selectedDevice)
                        bridge.remoteMediaAction(root.selectedDevice.deviceId, "Next")
                }
            }

            RowLayout {
                spacing: 8

                D.Label {
                    text: root.formatMediaTime(mediaPosition.value)
                    font: D.DTK.fontManager.t9
                    color: D.DTK.palette.windowText
                    textFormat: Text.PlainText
                }

                D.Slider {
                    id: mediaPosition
                    Layout.fillWidth: true
                    from: 0
                    to: Math.max(1, multimediaWindow.media.length || 0)
                    value: multimediaWindow.media.position || 0
                    enabled: !!multimediaWindow.media.canSeek
                    onValueChanged: {
                        if (pressed && root.selectedDevice)
                            bridge.setRemoteMediaPosition(root.selectedDevice.deviceId,
                                                          Math.round(value))
                    }
                }

                D.Label {
                    text: root.formatMediaTime(multimediaWindow.media.length || 0)
                    font: D.DTK.fontManager.t9
                    color: D.DTK.palette.windowText
                    textFormat: Text.PlainText
                }
            }

            RowLayout {
                spacing: 8

                IconActionButton {
                    iconName: (multimediaWindow.media.volume || 0) === 0
                        ? "audio-volume-muted" : "audio-volume-high"
                    buttonSize: 28
                    iconSize: 18
                    enabled: root.selectedReachable
                    onClicked: if (root.selectedDevice) {
                        bridge.setRemoteMediaVolume(root.selectedDevice.deviceId,
                                                    (multimediaWindow.media.volume || 0) === 0 ? 50 : 0)
                    }
                }

                D.Slider {
                    Layout.fillWidth: true
                    from: 0
                    to: 100
                    value: multimediaWindow.media.volume || 0
                    onValueChanged: {
                        if (pressed && root.selectedDevice)
                            bridge.setRemoteMediaVolume(root.selectedDevice.deviceId,
                                                        Math.round(value))
                    }
                }
            }
        }
    }

    // ---- 通知窗口 ----
    D.DialogWindow {
        id: notificationsWindow
        width: 460
        height: 480
        minimumWidth: 380
        minimumHeight: 320
        D.DWindow.windowRadius: D.DTK.platformTheme.windowRadius
        visible: false
        title: root.selectedDevice
            ? qsTr("通知 — %1").arg(root.selectedDevice.name)
            : qsTr("通知")
        readonly property var notifications: root.selectedDevice && root.selectedDevice.notifications
            ? root.selectedDevice.notifications : []

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 8

            RowLayout {
                Layout.fillWidth: true

                D.Label {
                    text: qsTr("设备通知")
                    font: D.DTK.fontManager.t6
                    color: D.DTK.palette.windowText
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                }

                ActionButton {
                    label: qsTr("全部关闭")
                    enabled: notificationsWindow.notifications.length > 0
                    onClicked: {
                        if (!root.selectedDevice)
                            return
                        var list = notificationsWindow.notifications
                        for (var i = 0; i < list.length; ++i) {
                            if (list[i].dismissable)
                                bridge.dismissNotification(root.selectedDevice.deviceId, list[i].id)
                        }
                    }
                }
            }

            D.Label {
                visible: notificationsWindow.notifications.length === 0
                text: qsTr("没有通知")
                font: D.DTK.fontManager.t8
                color: D.DTK.palette.windowText
                opacity: 0.55
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
                Layout.topMargin: 24
            }

            D.ListView {
                visible: count > 0
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 4
                model: notificationsWindow.notifications

                delegate: Item {
                    required property var modelData
                    width: ListView.view.width
                    height: notificationContent.implicitHeight + 16

                    ColumnLayout {
                        id: notificationContent
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 3

                        D.Label {
                            text: modelData.appName || qsTr("未知应用")
                            font: D.DTK.fontManager.t9
                            color: D.DTK.palette.windowText
                            opacity: 0.6
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                        }

                        D.Label {
                            visible: text.length > 0
                            text: modelData.title || ""
                            font: D.DTK.fontManager.t8
                            color: D.DTK.palette.windowText
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                        }

                        D.Label {
                            visible: text.length > 0
                            text: modelData.text || ""
                            font: D.DTK.fontManager.t9
                            color: D.DTK.palette.windowText
                            opacity: 0.78
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                        }

                        RowLayout {
                            Layout.fillWidth: true

                            Item { Layout.fillWidth: true }

                            ActionButton {
                                visible: modelData.repliable
                                label: qsTr("回复")
                                onClicked: replyWindow.openFor(modelData)
                            }

                            ActionButton {
                                visible: modelData.dismissable
                                label: qsTr("关闭")
                                onClicked: if (root.selectedDevice)
                                    bridge.dismissNotification(root.selectedDevice.deviceId,
                                                               modelData.id)
                            }
                        }
                    }
                }
            }
        }
    }

    // ---- 通知回复窗口 ----
    D.DialogWindow {
        id: replyWindow
        width: 400
        height: 250
        minimumWidth: 340
        minimumHeight: 200
        D.DWindow.windowRadius: D.DTK.platformTheme.windowRadius
        visible: false
        title: qsTr("回复通知 — %1").arg(replyWindow.deviceName)

        property string deviceId: ""
        property string notificationId: ""
        property string deviceName: ""

        function openFor(notification) {
            if (!root.selectedDevice || !notification)
                return
            deviceId = root.selectedDevice.deviceId
            deviceName = root.selectedDevice.name
            notificationId = notification.id
            replyField.text = ""
            visible = true
            requestActivate()
            Qt.callLater(function() { replyField.forceActiveFocus() })
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 10

            D.Label {
                text: qsTr("输入回复内容")
                font: D.DTK.fontManager.t9
                color: D.DTK.palette.windowText
                opacity: 0.7
                textFormat: Text.PlainText
                Layout.fillWidth: true
            }

            D.TextArea {
                id: replyField
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 60
                font: D.DTK.fontManager.t8
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                selectByMouse: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Item { Layout.fillWidth: true }

                ActionButton {
                    label: qsTr("取消")
                    onClicked: replyWindow.visible = false
                }

                ActionButton {
                    label: qsTr("发送")
                    onClicked: {
                        if (replyField.text.trim().length > 0)
                            bridge.replyNotification(replyWindow.deviceId,
                                                     replyWindow.notificationId,
                                                     replyField.text)
                        replyWindow.visible = false
                    }
                }
            }
        }
    }

    // ---- 音量控制窗口 ----
    D.DialogWindow {
        id: volumeWindow
        width: 440
        height: 400
        minimumWidth: 380
        minimumHeight: 300
        D.DWindow.windowRadius: D.DTK.platformTheme.windowRadius
        visible: false
        title: root.selectedDevice
            ? qsTr("音量控制 — %1").arg(root.selectedDevice.name)
            : qsTr("音量控制")
        readonly property var sinks: root.selectedDevice && root.selectedDevice.sinks
            ? root.selectedDevice.sinks : []

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 8

            D.Label {
                visible: volumeWindow.sinks.length === 0
                text: qsTr("设备没有可控制的音频输出")
                font: D.DTK.fontManager.t8
                color: D.DTK.palette.windowText
                opacity: 0.55
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
                Layout.topMargin: 24
            }

            D.ListView {
                visible: count > 0
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 8
                model: volumeWindow.sinks

                delegate: Item {
                    required property var modelData
                    width: ListView.view.width
                    height: volumeContent.implicitHeight + 12

                    ColumnLayout {
                        id: volumeContent
                        anchors.fill: parent
                        anchors.margins: 6
                        spacing: 4

                        D.Label {
                            text: modelData.description || modelData.name || qsTr("音频设备")
                            font: D.DTK.fontManager.t8
                            color: D.DTK.palette.windowText
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                        }

                        RowLayout {
                            spacing: 8

                            IconActionButton {
                                iconName: modelData.muted
                                    ? "audio-volume-muted" : "audio-volume-high"
                                buttonSize: 28
                                iconSize: 18
                                onClicked: if (root.selectedDevice)
                                    bridge.setRemoteSinkMuted(root.selectedDevice.deviceId,
                                                              modelData.name, !modelData.muted)
                            }

                            D.Slider {
                                Layout.fillWidth: true
                                from: 0
                                to: modelData.maxVolume || 100
                                value: modelData.volume || 0
                                onValueChanged: {
                                    if (pressed && root.selectedDevice)
                                        bridge.setRemoteSinkVolume(root.selectedDevice.deviceId,
                                                                   modelData.name,
                                                                   Math.round(value))
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // ---- 演示遥控窗口 ----
    D.DialogWindow {
        id: presentationWindow
        width: 380
        height: 190
        minimumWidth: 340
        minimumHeight: 160
        D.DWindow.windowRadius: D.DTK.platformTheme.windowRadius
        visible: false
        title: root.selectedDevice
            ? qsTr("演示遥控 — %1").arg(root.selectedDevice.name)
            : qsTr("演示遥控")

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12

            D.Label {
                text: qsTr("控制正在演示的设备")
                font: D.DTK.fontManager.t9
                color: D.DTK.palette.windowText
                opacity: 0.7
                textFormat: Text.PlainText
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                D.Button {
                    text: qsTr("上一页")
                    Layout.fillWidth: true
                    onClicked: if (root.selectedDevice)
                        bridge.sendRemoteKeyPress(root.selectedDevice.deviceId, "p", 0)
                }

                D.Button {
                    text: qsTr("下一页")
                    Layout.fillWidth: true
                    onClicked: if (root.selectedDevice)
                        bridge.sendRemoteKeyPress(root.selectedDevice.deviceId, "n", 0)
                }

                D.Button {
                    text: qsTr("全屏")
                    Layout.fillWidth: true
                    onClicked: if (root.selectedDevice)
                        bridge.sendRemoteKeyPress(root.selectedDevice.deviceId, "", 25)
                }
            }
        }
    }

    Rectangle {
        id: toast
        z: 10
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 12
        width: Math.min(parent.width - 32, 300)
        height: toastLabel.implicitHeight + 16
        radius: 8
        color: root.toastSuccess
            ? Qt.rgba(0, 0, 0, 0.78)
            : Qt.rgba(0.45, 0.08, 0.08, 0.94)
        opacity: 0
        visible: opacity > 0

        Behavior on opacity {
            NumberAnimation { duration: 160 }
        }

        D.Label {
            id: toastLabel
            x: 12
            y: 8
            width: toast.width - 24
            text: root.toastText
            color: "white"
            font: D.DTK.fontManager.t9
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
        }
    }

    Timer {
        id: toastTimer
        interval: 2800
        repeat: false
        onTriggered: toast.opacity = 0
    }
}
