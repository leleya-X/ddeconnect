# ddeconnect 桌面小组件

一个 DDE 桌面小组件插件：通过 **ddeconnect** 的桌面守护进程（`ddeconnectd`）的
D-Bus 接口，显示已配对手机/平板的在线状态、电量、移动网络，并在设备条目展开区中
提供设备操作和媒体控制。

本仓库是第三方 DDE 前端，不属于 KDE 项目；`ddeconnect` 名称仅用于说明所兼容的后端。
它与 ddeconnect 自带的 Plasma 小组件、GSConnect 的关系见
[DESIGN.md](DESIGN.md)。

![ddeconnect 桌面小组件预览](../../org.ddeconnect/preview.png)

## 功能

- 显示 ddeconnect 已配对设备，在线设备排在前面
- 在线/离线状态、电量、充电中状态、移动网络类型和信号强度
- 点击设备条目在列表中原地展开，不跳转二级页面；设备标题行参考 GSConnect 的
  设备菜单布局，显示设备名、电量与移动网络
- 按对端能力提供 **Ping**、**响铃**、**分享**（文件/文本/链接）、**发送剪贴板**、
  **浏览文件**、**远程命令**和**远程键盘输入**
- 媒体直接在展开区内显示：无媒体播放时显示“无媒体播放”，有媒体时显示曲目信息
  和上一首、播放/暂停、下一首控制
- 组件设置：显示离线设备、显示移动网络
- 多个实例各自独立；位置、尺寸、配置完全由 dde-plugin-manager 管理

## 依赖

运行：

- Deepin 27 / dde-shell，Qt 6（QML、QtDBus）和 DTK 6。
- **ddeconnect 守护进程** `ddeconnectd`，提供会话总线服务 `org.ddeconnect`。
  本插件不重新实现 ddeconnect 协议；守护进程未注册时会通过 D-Bus 请求激活它。
- 插件包内含已构建的 x86_64 原生 QML 后端；Deepin 上需要 Qt 6.8 运行时。

> 如果没有安装 ddeconnect 系统包，小组件会显示 “ddeconnect 未运行”，这是
> 预期行为。

构建：

- CMake、C++17 编译器、Qt 6 Core/DBus/Gui/Qml/Quick 开发包和 DTK 6 Gui 开发包。
- 在 Deepin 27 上对应的开发包是 `qt6-base-dev`、`qt6-declarative-dev` 和
  `libdtk6gui-dev`。

## 构建与安装

```bash
# 只编译原生后端（生成到 build/backend，并复制到插件目录）
./scripts/build-backend.sh

# 构建可安装插件包：dist/org.ddeconnect-<version>.tar.gz 与 .zip
./scripts/build-dist.sh

# 或者直接把源码树中的插件安装到当前用户
./scripts/install.sh
```

用管理器安装：打开小组件管理器 → **新插件** → 选择
`dist/org.ddeconnect-1.0.0.tar.gz`（或 `.zip`）。安装后管理器出现
**ddeconnect** 卡片，把它拖到桌面创建实例。

系统级安装（需要 root）：

```bash
sudo ./scripts/install.sh --system
```

## 设置

管理器编辑模式中的 **配置ddeconnect** 使用 DTK `DSettingsDialog` 显示设置：

- **显示离线设备**（默认开启）：关闭后只显示在线设备
- **显示移动网络**（默认开启）：显示 ddeconnect 上报的蜂窝网络类型和信号强度

设置保存在实例状态文件的 `config.ddeconnect.display.*` 下，每个实例独立。

## 实现说明

- `org.ddeconnect/main.qml`：桌面小组件界面，使用 DTK 控件和 `dde-shell`
  layer-shell；读取管理器写入的实例状态文件。
- `org.ddeconnect/backend/`：原生 QML 模块，`qmldir` +
  `libddeconnectbackend.so`；由 `main.qml` 的 `import "backend"` 加载。
- `widgets-backend/`：Qt 6 / QtDBus 后端源码。`DdeConnectBridge` 轮询
  `org.ddeconnect` 的设备列表、设备属性，以及 `battery`、
  `connectivity_report`、`remotecommands`、`mprisremote` 和 `remotekeyboard`
  子接口，并异步调用设备操作。
- `widgets-backend/plugin.cpp`：注册 QML 类型和 `image://ddeconnecticon/` 图标提供器；
  图标通过 DTK `DIconTheme` 解析。
- DDE 的 QML 模块没有 D-Bus/进程 API，所以需要用一个小型原生 QML 模块；
  dde-plugin-manager 会原样复制整个插件目录，因此原生模块随插件一起分发。

## 已知限制

- SMS 会话、联系人、通知中心和完整插件设置界面尚未接入；相应条目只在后端能力
  和前端实现都具备时显示。
- `sendnotifications` 等发送型插件按上游默认关闭，需要在设备插件配置中启用。
- 依赖 ddeconnect 守护进程及其插件；Daemon 未运行时界面会提示未运行。
- 原生后端按 x86_64 / Qt 6.8 构建；其他架构需要重新构建。

## 验证记录

- 后端探针 `build/backend/ddeconnect-probe` 在 CachyOS 上连接本机
  ddeconnect 26.12.0，读取到在线/离线各一台设备，以及电量、网络和插件能力。
- 在 Deepin 27（Qt 6.8）上使用会话总线上的 mock `org.ddeconnect` 服务
  离屏加载并渲染小组件；截图即上方预览。

## 没有 ddeconnect 时做界面测试

`tests/mock-ddeconnectd.py` 只在测试时模拟 ddeconnect 的 D-Bus 接口，不实现
连接协议。需要 `python3-dbus` 和 `python3-gi`。先确保没有真正的
`ddeconnectd` 占用会话总线，然后：

```bash
python3 tests/mock-ddeconnectd.py &
./scripts/build-backend.sh
./scripts/install.sh
```

再在小组件管理器中刷新或用 **新插件** 安装 `dist/` 下的插件包，把
**ddeconnect** 卡片拖到桌面即可看到模拟设备。测试结束后结束 mock 进程并卸载：

```bash
./scripts/uninstall.sh
```

## License

MIT。参考实现和 D-Bus 接口说明见 [DESIGN.md](DESIGN.md)。
