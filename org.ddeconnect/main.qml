// SPDX-License-Identifier: MIT
// DDE 桌面小组件：ddeconnect 设备状态与设备操作
import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import QtQuick.Dialogs as QD

import org.deepin.ds 1.0
import org.deepin.dtk 1.0 as D
import "backend"
import "components"

Window {
    id: root
    objectName: "kdeConnectWidget"
    width: 400
    height: 300
    color: "transparent"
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
    property string shareFileDeviceId: ""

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
        root.shareFileDeviceId = root.selectedDevice.deviceId
        shareFileDialog.open()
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

    // ---- DTK 小组件外观 ----
    D.DWindow.enabled: true
    D.DWindow.windowRadius: 18
    D.DWindow.enableBlurWindow: true
    D.DWindow.shadowOffset: Qt.point(0, 6)
    D.DWindow.shadowColor: Qt.rgba(0, 0, 0, 0.22)
    D.DWindow.borderColor: Qt.rgba(0, 0, 0, 0.18)
    palette: D.DTK.palette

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

    D.StyledBehindWindowBlur {
        control: parent
        anchors.fill: parent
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

        ListView {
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
    Window {
        id: shareInputWindow
        width: 380
        height: 220
        minimumWidth: 320
        minimumHeight: 180
        visible: false
        title: shareInputWindow.mode === "link"
            ? qsTr("分享链接 — %1").arg(shareInputWindow.deviceName)
            : qsTr("分享文本 — %1").arg(shareInputWindow.deviceName)
        color: D.DTK.palette.window
        palette: D.DTK.palette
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

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 8
                color: "transparent"

                Rectangle {
                    anchors.fill: parent
                    radius: parent.radius
                    color: D.DTK.palette.windowText
                    opacity: 0.06
                }

                TextEdit {
                    id: shareInputField
                    anchors.fill: parent
                    anchors.margins: 8
                    color: D.DTK.palette.windowText
                    font: D.DTK.fontManager.t8
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.Wrap
                    selectByMouse: true
                    focus: true
                }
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
    Window {
        id: remoteInputWindow
        width: 420
        height: 260
        minimumWidth: 340
        minimumHeight: 200
        visible: false
        title: qsTr("远程输入 — %1").arg(remoteInputWindow.deviceName)
        color: D.DTK.palette.window
        palette: D.DTK.palette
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

    QD.FileDialog {
        id: shareFileDialog
        title: qsTr("选择要分享的文件")
        fileMode: QD.FileDialog.OpenFiles
        onAccepted: {
            var urls = []
            for (var i = 0; i < selectedFiles.length; ++i)
                urls.push(selectedFiles[i].toString())
            bridge.shareFiles(root.shareFileDeviceId, urls)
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
