# ddeconnect — Deepin / DDE 实现说明

本仓库是 **ddeconnect**，即 KDE Connect 在 DDE 桌面上的实现。设备协议与
KDE Connect 保持兼容；包名、命令、本地 D-Bus、配置目录和 DDE 组件使用
ddeconnect 自己的标识。当前实现以 **KDE Connect 25.04.2** 为上游基础。
本地配置目录为 `~/.config/ddeconnect`；首次启动时会从旧的
`~/.config/kdeconnect` 迁移配对与证书数据。

本仓库提供 ddeconnect 的会话 D-Bus 后端；DDE 上的前端是
`dde-desktop-widgets` 仓库中的 `org.ddeconnect` 桌面组件。KDE Connect 上游的
Plasma 小组件、独立 App、KCM 等 GUI 前端不作为 ddeconnect 的桌面端构建。

## 为什么这样改

- KDE Connect 的架构是“core/daemon + D-Bus + 多个 UI”。ddeconnect 的 DDE 桌面
  组件使用 `org.ddeconnect` 的 D-Bus API，因此不需要重新实现连接协议；KDE Connect
  上游的 Plasma/KDE GUI 也不是 ddeconnect 的前端。
- Deepin 27 默认软件源目前没有 `kdeconnect` 包。
- 上游完整构建需要 `KF6People`、`KirigamiAddons`、ModemManagerQt、Plasma 系列
  依赖等；Deepin 27 上没有或不需要，且这些依赖大多只服务于被裁掉的前端。
- 目标环境验证版本：Deepin 27、Qt 6.8.0、KF6 6.6/6.10、GCC 12.3、CMake 3.31。

## 构建内容

- `ddeconnectd` 守护进程、`ddeconnect-cli` 命令行工具
- `libddeconnectcore` 和 D-Bus interface 库
- 设备插件：
  `kdeconnect_battery`、`kdeconnect_connectivity_report`、
  `kdeconnect_ping`、`kdeconnect_findmyphone`
- D-Bus 激活文件、XDG 自启动文件、图标、翻译和 `kdeconnect.notifyrc`

不构建的部分：Plasma applet、独立 App、KCM、托盘指示灯、URL handler、
文件管理器扩展、KIO 插件、SMS 应用以及不属于上面四个插件的其它设备插件。

## 对上游源码的修改

1. `CMakeLists.txt`：只查找并构建上述 ddeconnect 后端组件；移除 KirigamiAddons、
   KF6People、KF6StatusNotifierItem、KCMUtils、Plasma、QML 等不用的查找项和子目录。
2. `plugins/CMakeLists.txt`：只构建 `battery`、`connectivity_report`、`ping`、
   `findmyphone` 四个插件。
3. `core/CMakeLists.txt`：默认关闭 Bluetooth 后端。
4. `daemon/ddeconnectd.cpp` + `daemon/CMakeLists.txt`：去掉无用的
   `QQuickStyle`/Qt QuickControls2 依赖；守护进程本身没有任何窗口 UI。
5. `plugins/battery/batteryplugin.{h,cpp}`：从较新的 KDE Connect 回移
   `hasBattery` 和 `iconName` 两个 D-Bus 属性。DDE 小组件用 `hasBattery`
   判断是否显示电量，而 KDE Connect 25.04.2 本身没有这个属性；
   回移后不需要修改小组件前端。
6. 应用 Debian `kdeconnect` 25.04.2-1+deb13u1 的
   `check-that-device-id-doesnt-change-during-handshake.patch`。
7. 新增 Deepin 适配脚本：
   `scripts/build-deepin.sh`、`scripts/install-user.sh`、
   `scripts/uninstall-user.sh`、`scripts/package-deb.sh`、`scripts/gen-depends.py`。

没有回移 `activeProviderNames`、`reachableAddresses` 等较新的设备属性；当前
DDE 小组件不显示这些字段，不影响设备状态、电量和操作按钮。

## 与 DDE 小组件的接口

DDE 小组件使用下面这些 ddeconnect D-Bus 接口：

```
org.ddeconnect
  /modules/ddeconnect
    org.ddeconnect.daemon
      devices(onlyReachable, onlyPaired)
  /modules/ddeconnect/devices/<id>
    org.ddeconnect.device
      name, type, isPaired, isReachable, supportedPlugins
    /battery
      charge, isCharging, hasBattery, iconName
    /connectivity_report
      cellularNetworkType, cellularNetworkStrength
    /ping
      sendPing()
    /findmyphone
      ring()
```

`battery.hasBattery` 是本实现回移的属性，测试确认 25.04.2 后端可返回它。

## 小组件原生 QML 桥

`org.ddeconnect` 桌面组件的 QML 通过 `DdeConnectBackend` 模块读取上述
D-Bus 接口。这一 Qt QML 桥的 C++ 源码、插件注册、构建脚本和 mock 测试已从组件
仓库移入本仓库的 `widgets-backend/`；`dde-desktop-widgets` 的组件目录中只保留
运行所需的 `qmldir` 和已构建模块，不再保留其源码。

当 `org.ddeconnect` 尚未注册时，桥会请求 D-Bus 激活；因此即使登录早期
daemon 还未由 XDG 自启动拉起，小组件也会通过 D-Bus 自动启动它。

## 设备兼容性

为与 KDE Connect 设备互通，设备协议层的以下标识保留 KDE Connect 原文：

- mDNS 服务类型 `_kdeconnect._udp`
- 数据包类型 `kdeconnect.*`
- 设备插件 ID（如 `kdeconnect_battery`、`kdeconnect_ping`）

DDE 本地服务使用 `org.ddeconnect`，不占用 `org.kde.kdeconnect`。

## 构建依赖（Deepin 27）

```bash
sudo apt-get install -y --no-install-recommends \
  cmake ninja-build g++ pkg-config gettext extra-cmake-modules \
  qt6-base-dev qt6-tools-dev qt6-tools-dev-tools qt6-declarative-dev \
  libkf6coreaddons-dev libkf6config-dev libkf6configwidgets-dev \
  libkf6i18n-dev libkf6kio-dev libkf6dbusaddons-dev \
  libkf6notifications-dev libkf6solid-dev libkf6windowsystem-dev \
  libkf6crash-dev libkf6colorscheme-dev libkf6service-dev \
  libkf6guiaddons-dev libssl-dev
```

## 构建

```bash
./scripts/build-deepin.sh
```

默认 `BUILD_TYPE=Release`，安装前缀 `/usr`，库目录
`lib/x86_64-linux-gnu`。构建产物在 `build/bin/`。

## 安装

### 用户级（无需 root）

用户级安装方式：

```bash
./scripts/install-user.sh
```

脚本会把后端安装到 `~/.local/libexec/ddeconnect`，在
`~/.local/bin/` 生成 `ddeconnectd`、`ddeconnect-cli` 包装器，并创建
`ddeconnect.service` systemd 用户服务（enabled，登录后自动启动）。
安装目录、D-Bus 激活文件和 systemd 服务都只影响当前用户。

```bash
systemctl --user status ddeconnect.service
~/.local/bin/ddeconnect-cli -l
./scripts/uninstall-user.sh
```

### 系统级 deb

```bash
./scripts/package-deb.sh
sudo apt install ./dist/ddeconnect_25.04.2-dde1_amd64.deb
```

系统包安装 `/etc/xdg/autostart/org.ddeconnect.daemon.desktop` 和
`/usr/share/dbus-1/services/org.ddeconnect.service`：前者用于登录自启动，
后者允许 D-Bus 按需激活 `ddeconnectd`。当前 Deepin 27 会话中的 daemon
由 D-Bus 激活启动。

如果之前运行过 `install-user.sh`，在安装系统包前先执行
`./scripts/uninstall-user.sh`，避免个人目录中的旧 daemon/服务遮蔽系统安装。

系统包名是 `ddeconnect`，声明与 KDE Connect 的发行包互斥，避免两套使用同一
设备协议的 daemon 同时运行。

### DDE 桌面组件

后端只提供 D-Bus 和设备协议；DDE 前端来自 `dde-desktop-widgets` 的
`org.ddeconnect` 组件。它按 DDE 第三方组件的标准用户目录安装到
`~/.local/share/dde-shell/org.ddeconnect`，其中必须包含已构建的
`backend/libddeconnectbackend.so`。既有桌面实例的 `pluginId` 同步更新为
`org.ddeconnect`，重启管理器后可恢复原位置和尺寸的实例。

## 配对和前端

前端是 DDE 桌面小组件，目前只列已配对设备，并显示在线状态、电量、移动网络
和 Ping/响铃按钮；配对界面还没有做进小组件。配对可以先用 CLI：

```bash
# 用户级安装
~/.local/bin/ddeconnect-cli -l
~/.local/bin/ddeconnect-cli -d <设备ID> --pair

# 系统级安装
ddeconnect-cli -l
ddeconnect-cli -d <设备ID> --pair
```

在手机/另一端确认配对请求即可。配对成功后，DDE 小组件会在大约 2 秒轮询周期内
出现该设备。需要解锁或接受配对请求时，后端仍提供完整的 D-Bus 方法；CLI
没有单独的“accept”参数。

## 验证记录

- 改名前的 KDE Connect 25.04.2 安装与 CachyOS 的 KDE Connect 配对到同一局域网（地址
  `172.16.116.1`），Deepin 侧读取到：
  - 设备名称 `LP21`，类型 `laptop`，在线且已配对；
  - `battery.hasBattery = true`，`battery.charge = 78`，`battery.iconName`；
  - `kdeconnect_ping`、`kdeconnect_findmyphone` 等插件被 daemon 加载。
- 改名后的 ddeconnect 在 Deepin 27 上完成 Release 构建；使用临时配置启动时
  注册 `org.ddeconnect`，D-Bus `devices` 调用正常；`KPluginMetaData` 能找到
  `kdeconnect_battery`、`kdeconnect_connectivity_report`、`kdeconnect_findmyphone`
  和 `kdeconnect_ping` 四个设备插件。
- 将旧 `~/.config/kdeconnect` 复制到临时目录后启动新后端，配置目录会自动迁移为
  `ddeconnect`，配对证书与 `trusted_devices` 保留。
- 在 Deepin 27 上通过
  `apt install ./dist/ddeconnect_25.04.2-dde1_amd64.deb` 完成系统级安装，
  旧用户级 `kdeconnectd-dde` 服务、包装器和 `~/.local/libexec/kdeconnect-dde`
  已移除；系统 `/usr/bin/ddeconnectd` 由 D-Bus 激活运行。
- `org.ddeconnect` 组件安装到 `~/.local/share/dde-shell/org.ddeconnect`，
  管理器实例的 `pluginId` 更新并重启管理器后，新的
  `dde-shell -p org.ddeconnect` 进程正常运行；新 QML 桥探针读取到设备 `LP21`、
  `batteryCharge = 78`、`hasPing = true`、`hasFindMyPhone = true`，且没有 QML
  加载错误。
- 终止系统 daemon 后，运行中的 `org.ddeconnect` 小组件会通过 D-Bus 请求激活，
  `/usr/bin/ddeconnectd` 自动重新启动，配对设备 `LP21` 仍显示为已配对和可访问。
- 使用真实联调数据和 DDE 小组件的应用内 QML 离屏渲染，确认前端显示设备、电量、
  按钮（见 `docs/deepin-27-widget.png`）；截图标题使用 ddeconnect 产品名。
- 该联调曾临时把 CachyOS 的 KDE Connect 与本机配对；本机设置可随时解除。

## 已知限制

- 只包含本小组件使用的四个设备插件；通知镜像、剪贴板、文件传输、SMS、媒体
  控制等没有构建。
- 不构建 ddeconnect 的 GUI/KCM；前端由 DDE 小组件负责。
- 小组件当前不显示未配对设备，也没有配对 UI。
- 基于 KDE Connect 25.04.2；较新版本才有的 `activeProviderNames` 等属性未回移。
- 不包含 `data/` 下的文件管理器集成项（例如“通过 ddeconnect 发送”菜单）；
  那需要 `kdeconnect-handler` 前端，当前不在范围内。

## 许可证

上游 KDE Connect 代码的许可证逐文件标注，同时见 `LICENSES/`。本实现的修改
沿用上游相应文件的许可证；本实现新增的 `scripts/` 脚本和说明文档按
GPL-2.0-or-later 提供。打包时随附完整许可证文本。
