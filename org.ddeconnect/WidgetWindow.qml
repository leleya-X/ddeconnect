// SPDX-License-Identifier: MIT
// 共享的桌面组件窗口背景：与 dde-shell PanelPopupWindow 一致的 DTK 毛玻璃风格
import QtQuick
import QtQuick.Window
import org.deepin.ds
import org.deepin.dtk as D
import org.deepin.dtk.style as DStyle

Window {
    id: window
    color: "transparent"
    property int windowRadius: D.DTK.platformTheme.windowRadius < 0
                                ? 4
                                : D.DTK.platformTheme.windowRadius
    palette: D.DTK.palette

    D.ColorSelector.family: D.Palette.CrystalColor
    D.DWindow.themeType: D.DTK.themeType
    D.DWindow.enabled: true
    D.DWindow.windowRadius: window.windowRadius
    D.DWindow.enableBlurWindow: true
    D.DWindow.enableSystemResize: false
    D.DWindow.enableSystemMove: false
    D.DWindow.shadowOffset: Qt.point(0, 5)
    D.DWindow.shadowColor: D.DTK.themeType === D.ApplicationHelper.DarkType
                             ? Qt.rgba(0, 0, 0, 0.5)
                             : Qt.rgba(0, 0, 0, 0.2)

    D.StyledBehindWindowBlur {
        control: parent
        anchors.fill: parent

        function blendColorAlpha(fallback) {
            var appearance = DS.applet("org.deepin.ds.dde-appearance")
            if (!appearance || appearance.opacity < 0)
                return fallback
            return appearance.opacity
        }

        blendColor: {
            if (valid) {
                return DStyle.Style.control.selectColor(
                            undefined,
                            Qt.rgba(235 / 255.0, 235 / 255.0, 235 / 255.0,
                                    blendColorAlpha(0.6)),
                            Qt.rgba(0, 0, 0, blendColorAlpha(85 / 255.0)))
            }
            return DStyle.Style.control.selectColor(
                        undefined,
                        DStyle.Style.behindWindowBlur.lightNoBlurColor,
                        DStyle.Style.behindWindowBlur.darkNoBlurColor)
        }
    }
}
