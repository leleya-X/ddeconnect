// SPDX-License-Identifier: MIT
// 共享的桌面组件窗口背景：DTK 原生毛玻璃 + 圆角 + 极淡底色
import QtQuick
import QtQuick.Window
import org.deepin.dtk 1.0 as D

Window {
    id: window
    color: "transparent"
    property int windowRadius: 18
    palette: D.DTK.palette

    D.DWindow.enabled: true
    D.DWindow.windowRadius: window.windowRadius
    D.DWindow.enableBlurWindow: true
    D.DWindow.shadowOffset: Qt.point(0, 6)
    D.DWindow.shadowColor: Qt.rgba(0, 0, 0,
                                   D.DTK.themeType === D.ApplicationHelper.DarkType
                                   ? 0.30 : 0.12)
    D.DWindow.borderColor: Qt.rgba(0, 0, 0,
                                   D.DTK.themeType === D.ApplicationHelper.DarkType
                                   ? 0.7 : 0.1)

    D.StyledBehindWindowBlur {
        control: parent
        anchors.fill: parent
        z: -1
    }

    Rectangle {
        anchors.fill: parent
        radius: window.windowRadius
        color: Qt.rgba(D.DTK.palette.window.r,
                       D.DTK.palette.window.g,
                       D.DTK.palette.window.b,
                       0.02)
        z: -1
    }
}
