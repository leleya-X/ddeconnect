# 设计说明：KDE Connect 桌面小组件

## 1. 参考实现

### KDE Connect

KDE Connect 的桌面端由 `kdeconnectd` 守护进程和设备插件组成，设备、配对、连接以及
各功能插件都通过会话总线 `org.kde.kdeconnect` 暴露。桌面界面对这些接口的消费方式
可以直接在 KDE Connect 的 Plasma 小组件中看到。

本机安装的 KDE Connect 26.12.0 里：

- Plasma 小组件位于 `/usr/share/plasma/plasmoids/org.kde.kdeconnect/`，
  `contents/ui/main.qml` 使用 `KDEConnect.DevicesModel`，显示过滤器为
  `Paired | Reachable`；完整视图的 `DeviceDelegate.qml` 为每个设备创建
  `Battery`、`Connectivity`、`Clipboard`、`FindMyPhone`、`Sftp`、`Share`、`SMS`
  等子组件。
- QML 模块位于 `/usr/lib/qt6/qml/org/kde/kdeconnect/`，类型包括
  `DevicesModel`、`DeviceDbusInterface`、`BatteryDbusInterface`、
  `ConnectivityReportDbusInterface` 等。
- `Battery.qml` 读取 `charge`、`isCharging`、`hasBattery`、`iconName`；
  `Connectivity.qml` 读取 `cellularNetworkType`、`cellularNetworkStrength`。
- `DeviceDelegate.qml` 的菜单通过插件接口调用 Share、Clipboard、FindMyPhone、
  SFTP 和 SMS 等动作。

实际 D-Bus 结构（本机 `kdeconnectd` introspection）：

```
org.kde.kdeconnect
  /modules/kdeconnect
    org.kde.kdeconnect.daemon
      devices(bool onlyReachable, bool onlyPaired) -> QStringList
  /modules/kdeconnect/devices/<id>
    org.kde.kdeconnect.device
      name, isReachable, isPaired, type, supportedPlugins, activeProviderNames
    /battery            org.kde.kdeconnect.device.battery
      charge, isCharging, hasBattery
    /connectivity_report org.kde.kdeconnect.device.connectivity_report
      cellularNetworkType, cellularNetworkStrength
    /ping               org.kde.kdeconnect.device.ping
      sendPing()
    /findmyphone        org.kde.kdeconnect.device.findmyphone
      ring()
```

KDE Connect 当前的插件名在 `supportedPlugins` 中使用
`kdeconnect_ping`、`kdeconnect_battery`、`kdeconnect_findmyphone` 这样的完整名称；
实际可访问的设备还会提供对应的 `/ping` 等子对象。

### GSConnect

GSConnect 是给 GNOME Shell 的独立实现，使用 GJS 写桌面端服务与扩展，并有自己的
会话 D-Bus 服务 `org.gnome.Shell.Extensions.GSConnect`。Debian 包的系统文件列表
中可见 `service/daemon.js`、`service/core.js`、`service/utils/dbus.js` 等文件；
其 wiki 也说明它可以在没有 GNOME 环境的命令行场景下运行服务。

它并**不**实现和 KDE Connect 相同的 `org.kde.kdeconnect` D-Bus 接口，
是完整的独立协议实现（见 kdeconnect-chrome-extension 的 issue #50）。它的面板指示器
和菜单又深度依赖 GNOME Shell。因此，对于 DDE 上的这个小部件，有两条路：

1. 复用 KDE Connect 守护进程的 D-Bus API（本实现采用，前端不需要重新实现协议）。
2. 自己实现 KDE Connect 协议和独立守护进程（工程量远大于一个桌面小组件）。

GSConnect 的分组、设备状态和快捷动作交互仍作为 UX 参考：它把“已配对设备、在线状态、
电量、快捷动作”放在同一个设备视图中，这也是本小组件首版的布局基础。

参考：

- [KDE Connect](https://invent.kde.org/network/kdeconnect-kde)
- [GSConnect](https://github.com/GSConnect/gnome-shell-extension-gsconnect)
- [GSConnect: CLI usage without GNOME environment](https://github.com/GSConnect/gnome-shell-extension-gsconnect/wiki/CLI-usage-without-Gnome-environment)
- [Debian GSConnect 文件列表](https://packages.debian.org/sid/all/gnome-shell-extension-gsconnect/filelist)
- [GSConnect 不是 KDE Connect D-Bus 兼容实现](https://github.com/pdf/kdeconnect-chrome-extension/issues/50)

## 2. DDE 侧架构

DDE 的 `org.deepin.ds 1.0` QML 模块提供 layer-shell、Applet、Containment 等类型，
但没有把 D-Bus 或外部进程暴露给 QML 的标准类型；`org.deepin.dtk 1.0` 主要提供
控件和主题。因此只写 QML 无法直接读取 KDE Connect 的 D-Bus。

本实现将一个原生 QML 模块放在插件包内：

```
org.example.kdeconnect/
  main.qml
  ActionButton.qml
  backend/
    qmldir
    libkdeconnectbackend.so
```

`main.qml` 通过相对目录 import 加载后端。验证过 Qt 6.8 下 QML 可以从插件目录的
`backend/` 加载原生插件。这个方式不需要改动 DDE 或 dde-plugin-manager，只需要
把插件包作为普通小组件安装。

`KdeConnectBridge` 在插件可见时启动 2 秒轮询，读取设备列表并逐个读取设备根属性、
电池、连接信息；只有在线设备才会查询子接口。动作使用异步 D-Bus 调用，失败时给出
简短提示并写日志。实现不依赖 KDE Connect 的 QML 模块或 KDE Frameworks，仅使用
Qt 6 Core、DBus、Qml。

## 3. 界面

- 主标题 `KDE Connect`，右侧显示在线设备数。
- 设备卡片按在线优先排列；在线为绿色圆点，离线卡片淡化。
- 每个设备显示名称、状态、电量条/百分比、充电状态、网络制式和信号强度。
- 在线且支持相应插件时显示紧凑的 `Ping`、`响铃` 按钮。
- 未找到 KDE Connect、没有配对设备、所有已配对设备离线（且隐藏离线设备）时显示
  对应占位提示。
- 小组件使用 `LayerButtom` 而不是点击穿透的 `LayerBackground`，因为按钮需要
  接收鼠标。拖动、缩放、位置和实例配置仍由小组件管理器负责。

## 4. 首版范围与后续

已实现：已配对设备状态、电量、移动网络、Ping、响铃、两个显示设置、多实例。

未实现：配对流程（依赖 KDE Connect 应用）、通知镜像/回复、剪贴板、文件分享、
SMS、MPRIS、SFTP 等。KDE Connect 的 `DeviceDelegate` 对这些功能的集成方式是
后续扩展的主要参考。

## 5. 验证

- 本机（CachyOS，KDE Connect 26.12.0）用
  `build/backend/kdeconnect-probe` 读取到两台设备（一在线一离线）、在线设备的
  87% 电量和 5G 信号，以及 Ping/响铃插件。
- Deepin 27（Qt 6.8）上用会话总线的 mock `org.kde.kdeconnect` 服务验证了
  设备列表、电量和网络字段，并离屏渲染出小组件界面。
- 原生后端为 x86_64/Qt 6.8 构建；源码构建脚本和安装包在 `scripts/`。
