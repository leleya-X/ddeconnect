# KDE Connect 桌面小组件

一个 DDE 桌面小组件插件：通过 **KDE Connect** 的桌面守护进程（`kdeconnectd`）的
D-Bus 接口，显示已配对手机/平板的在线状态、电量、移动网络，并支持 **Ping** 和 **响铃**。

本仓库是第三方 DDE 前端，不属于 KDE 项目；`KDE Connect` 名称仅用于说明所兼容的后端。
它与 KDE Connect 自带的 Plasma 小组件、GSConnect 的关系见
[DESIGN.md](DESIGN.md)。

![KDE Connect 桌面小组件预览](../../org.example.kdeconnect/preview.png)

## 功能

- 显示 KDE Connect 已配对设备，在线设备排在前面
- 在线/离线状态、电量、充电中状态、移动网络类型和信号强度
- 对在线设备执行 **Ping**（KDE Connect `ping` 插件）或 **响铃**（`findmyphone` 插件）
- 组件设置：显示离线设备、显示移动网络
- 多个实例各自独立；位置、尺寸、配置完全由 dde-plugin-manager 管理

## 依赖

运行：

- Deepin 27 / dde-shell，Qt 6（QML、QtDBus）。
- **KDE Connect 守护进程** `kdeconnectd`，提供会话总线服务 `org.kde.kdeconnect`。
  本插件不重新实现 KDE Connect 协议，也不启动守护进程。
- 插件包内含已构建的 x86_64 原生 QML 后端；Deepin 上需要 Qt 6.8 运行时。

> 这台 Deepin 27 当前默认 apt 源和应用商店索引中未找到 `kdeconnect` 包；
> 如果没有守护进程，小组件会显示 “KDE Connect 未运行”，这是预期行为。

构建：

- CMake、C++17 编译器、Qt 6 Core/DBus/Qml 开发包。
- 在 Deepin 27 上对应的开发包是 `qt6-base-dev`、`qt6-declarative-dev`。

## 构建与安装

```bash
# 只编译原生后端（生成到 build/backend，并复制到插件目录）
./scripts/build-backend.sh

# 构建可安装插件包：dist/org.example.kdeconnect-<version>.tar.gz 与 .zip
./scripts/build-dist.sh

# 或者直接把源码树中的插件安装到当前用户
./scripts/install.sh
```

用管理器安装：打开小组件管理器 → **新插件** → 选择
`dist/org.example.kdeconnect-1.0.0.tar.gz`（或 `.zip`）。安装后管理器出现
**KDE Connect** 卡片，把它拖到桌面创建实例。

系统级安装（需要 root）：

```bash
sudo ./scripts/install.sh --system
```

## 设置

管理器编辑模式中的 **配置KDE Connect** 使用 DTK `DSettingsDialog` 显示设置：

- **显示离线设备**（默认开启）：关闭后只显示在线设备
- **显示移动网络**（默认开启）：显示 KDE Connect 上报的蜂窝网络类型和信号强度

设置保存在实例状态文件的 `config.kdeconnect.display.*` 下，每个实例独立。

## 实现说明

- `org.example.kdeconnect/main.qml`：桌面小组件界面，使用 DTK 控件和 `dde-shell`
  layer-shell；读取管理器写入的实例状态文件。
- `org.example.kdeconnect/backend/`：原生 QML 模块，`qmldir` +
  `libkdeconnectbackend.so`；由 `main.qml` 的 `import "backend"` 加载。
- `src/backend/`：Qt 6 / QtDBus 后端源码。`KdeConnectBridge` 轮询
  `org.kde.kdeconnect` 的设备列表、设备属性，以及 `battery`、
  `connectivity_report` 子接口，并异步调用 `ping` / `findmyphone`。
- DDE 的 QML 模块没有 D-Bus/进程 API，所以需要用一个小型原生 QML 模块；
  dde-plugin-manager 会原样复制整个插件目录，因此原生模块随插件一起分发。

## 已知限制

- 目前只做状态展示 + Ping/响铃，没有通知镜像、文件传输、短信或 MPRIS 控制。
- 依赖 KDE Connect 守护进程及其插件；Daemon 未运行时界面会提示未运行。
- 原生后端按 x86_64 / Qt 6.8 构建；其他架构需要重新构建。

## 验证记录

- 后端探针 `build/backend/kdeconnect-probe` 在 CachyOS 上连接本机
  KDE Connect 26.12.0，读取到在线/离线各一台设备，以及电量、网络和插件能力。
- 在 Deepin 27（Qt 6.8）上使用会话总线上的 mock `org.kde.kdeconnect` 服务
  离屏加载并渲染小组件；截图即上方预览。

## 没有 KDE Connect 时做界面测试

`tests/mock-kdeconnectd.py` 只在测试时模拟 KDE Connect 的 D-Bus 接口，不实现
连接协议。需要 `python3-dbus` 和 `python3-gi`。先确保没有真正的
`kdeconnectd` 占用会话总线，然后：

```bash
python3 tests/mock-kdeconnectd.py &
./scripts/build-backend.sh
./scripts/install.sh
```

再在小组件管理器中刷新或用 **新插件** 安装 `dist/` 下的插件包，把
**KDE Connect** 卡片拖到桌面即可看到模拟设备。测试结束后结束 mock 进程并卸载：

```bash
./scripts/uninstall.sh
```

## License

MIT。参考实现和 D-Bus 接口说明见 [DESIGN.md](DESIGN.md)。
