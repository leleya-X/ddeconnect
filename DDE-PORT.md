# ddeconnect — Deepin / DDE 实现说明

本仓库是 **ddeconnect**，即 KDE Connect 在 DDE 桌面上的实现。设备协议与
KDE Connect 保持兼容；包名、命令、本地 D-Bus、配置目录和 DDE 组件使用
ddeconnect 自己的标识。当前实现以 **KDE Connect 25.04.2** 为上游基础。
本地配置目录为 `~/.config/ddeconnect`；首次启动时会从旧的
`~/.config/kdeconnect` 迁移配对与证书数据。

本仓库提供 ddeconnect 的会话 D-Bus 后端和系统级 `org.ddeconnect` 桌面组件；
组件随 ddeconnect 包安装到 `/usr/share/dde-shell/org.ddeconnect`，前端源码同时
位于本仓库 `org.ddeconnect/` 与独立的 `dde-desktop-widgets` 仓库。KDE Connect 上游的
Plasma 小组件及其 declarative plugin、独立 App、托盘指示灯、KCM 前端、KIO
插件、URL handler、KDE 文件管理器扩展、SMS 应用和上游 GUI 测试已从源码树移除。

## 当前范围

- 使用上游 KDE Connect 的设备插件体系，恢复了 Linux 下 28 个设备插件的构建。
- 桌面通知、图标查找、打开文件夹等有 DTK 等价能力的部分改用 DTK；不再直接
  使用对应的 KNotification、KIconLoader 或 KIO/KService 实现。
- 独立的设置界面 `ddeconnect-settings` 提供与 KDE Connect KCM 等价的设备管理
  和插件配置功能：设备列表、配对、本机重命名、链路开关、插件开关，以及六个
  插件配置页。界面直接使用 DTK 标准组件与主题样式，不复刻 KDE/Kirigami 视觉；
  旧的上游插件 KCM 源码已移除。
- 设备协议层继续使用 KDE Connect 的设备 ID、数据包和 mDNS 标识；ddeconnect
  只替换本机服务、配置和 DDE 前端标识。

## 构建内容

- `ddeconnectd` 守护进程、`ddeconnect-cli` 命令行工具。
- `libddeconnectcore`、D-Bus interface 库和原生 QML 桥。
- 设备插件（28 个）：

  `battery`、`bigscreen`、`clipboard`、`connectivity_report`、`contacts`、
  `findmyphone`、`findthisdevice`、`lockdevice`、`mousepad`、`mpriscontrol`、
  `mprisremote`、`notifications`、`pausemusic`、`ping`、`presenter`、
  `remotecommands`、`remotecontrol`、`remotekeyboard`、`remotesystemvolume`、
  `runcommand`、`screensaver_inhibit`、`sendnotifications`、`sftp`、`share`、
  `sms`、`systemvolume`、`telephony`、`virtualmonitor`。

- 独立的 DTK 设置应用 `ddeconnect-settings`。主界面是与 KDE Connect 类似的
  设备控制页：设备连接状态、可用/已记住设备、配对/接受/拒绝、Ping，以及
  多媒体控制、通知、远程输入、运行命令、演示遥控、音量控制、查找此设备、
  锁定/解锁、发送剪贴板、分享文件、使用设备作为外接监视器等远程控制项；
  左上角“配置插件”
  按钮进入插件配置页，提供插件启停和 `clipboard`、`findthisdevice`、
  `pausemusic`、`runcommand`、`sendnotifications`、`share` 六种插件配置。
  本机重命名、刷新和连接方式开关保留在侧栏/控制页中。
  配套安装 `/usr/share/applications/org.ddeconnect-settings.desktop`。
- 系统级桌面组件 `org.ddeconnect`：组件 QML、`metadata.json`、`settings.json`、
  预览图、`backend/qmldir` 和由顶层构建生成的 `libddeconnectbackend.so`，安装到
  `/usr/share/dde-shell/org.ddeconnect`，供 dde-shell 和 dde-plugin-manager 使用。
- D-Bus 激活文件、XDG 自启动文件、图标和翻译。

![ddeconnect-settings 标准 DTK 设置界面](docs/ddeconnect-settings.png)

已移除的部分：

- KDE Connect 上游的 Plasma applet、独立设置 App、托盘指示灯、KCM 前端、
  KIO 插件、URL handler、KDE 文件管理器扩展、SMS 应用、旧插件配置 KCM 源码及
  上游 GUI 测试。ddeconnect 的设备与插件配置由自己的 DTK 设置应用提供。
- `mmtelephony` 设备插件：Deepin 27 当前软件源没有可用的
  `KF6ModemManagerQt`，构建时该插件目录会被跳过。其余 28 个设备插件均已构建。
  如果目标系统提供 `KF6ModemManagerQt`，`plugins/CMakeLists.txt` 会自动加入
  `mmtelephony`。

## DTK 与 KF6 的分工

原则是：**DTK 有直接等价能力的地方使用 DTK；DTK 没有等价能力的地方保留
KF6/DKF，不做为了去除 KF6 而进行的核心重写。**

已经迁移的部分：

- 桌面通知：`KNotification` → DTK `DNotifySender`，封装为
  `core/ddenotification.{h,cpp}`。保留 actions、默认动作、通知关闭和回复入口，
  并监听 `org.freedesktop.Notifications` 与
  `org.deepin.dde.Notification1` 的动作信号。通知中的应用标识使用 DDE 可识别的
  `org.ddeconnect.daemon`。
- 图标查找：`KIconLoader`/`KIconTheme` → DTK `DIconTheme`。
- 打开文件夹：`KIO::OpenUrlJob` 与 Dolphin Places 集成 →
  DTK `DDesktopServices::showFolder`。
- 剪贴板：`KSystemClipboard` → Qt `QClipboard`（DTK 没有对应的剪贴板封装）。
- 默认应用/协议处理：分享插件中的 KService/KApplicationTrader 改为
  `QDesktopServices`；虚拟显示器的协议处理检查改为 `xdg-mime`。
- 配置存储：`KConfig`/`KSharedConfig` 改为 Qt `QSettings`，保留每个设备/插件的
  现有配置文件语义；小组件设置继续使用 DTK `DSettingsDialog`。
- X11 `KStartupInfo` 启动 ID 逻辑已移除；DDE 会话使用 Wayland 时不需要这段
  X11 专用代码。
- 启动设置应用：`KIO::CommandLauncherJob` → Qt `QProcess`，并保留
  `XDG_ACTIVATION_TOKEN` 传递；不再使用 KIO 的 Kuiserver 任务跟踪器，
  上传任务和分享任务的 `jobTracker()->registerJob()` 调用已移除。
- 崩溃处理：移除 `KCrash::initialize()`（`drkonqi` 是 KDE 专用组件，DDE
  会话没有对应宿主）。
- 设置界面：`ddeconnect-settings` 使用 DTK `DApplication`、`DMainWindow`、
  `DDialog`、`DFileDialog`、`DLineEdit`、`DLabel`、`DListView`、
  `DTableView`、`DCheckBox`、`DGroupBox`、`DRadioButton`、
  `DSpinBox`、`DProgressBar`、`DMenu`、`DFontSizeManager`、`DIconTheme`、
  `DGuiApplicationHelper`；设备列表、插件列表和行操作使用 DTK 标准
  `DListView`、`DStandardItem`、`DViewItemAction` 与 `DStyledItemDelegate`，
  配置数据通过后端的 `KdeConnectPluginConfig` 读写。
  界面控件不使用 KF6 KCM/Kirigami；Qt 仅用于没有 DTK 等价物的布局、模型、
  JSON/文件、D-Bus 和媒体播放等基础设施，KF6 仅保留 `KPluginMetaData`
  （插件元数据）和接口层的翻译等非 UI 依赖。
- 新增 `Dtk6::Widget` 的 CMake 依赖，设置应用使用系统包 `libdtk6widget`。

仍然保留 KF6/DKF 的部分：

- 插件系统（`KPluginFactory`、`KPluginMetaData`）、本地化（`KLocalizedString`）。
- `KJob`（KF6 CoreAddons）的文件任务进度信号。
- `KDBusService`、`KAboutData`。
- `KF6::Solid`、`KF6::PulseAudioQt`、`KF6::ModemManagerQt`（可用时用于
  `mmtelephony`）。
- 上游插件配置 KCM 源码已随 KCM 前端一起移除；DDE 的等效配置界面由 DTK
  设置应用提供。

## 对上游源码的主要修改

1. `CMakeLists.txt`：恢复完整设备插件的 Qt/KF6 查找，加入 DTK、PulseAudioQt、
   Wayland、xkbcommon、DBus；重新加入完整插件目录。设置应用作为新的
   `settings/` 子目录构建。KF6 只查找仍在使用的组件：
   `CoreAddons DBusAddons I18n Solid`；PulseAudioQt 和 ModemManagerQt
   仍按平台/插件需要单独查找。上游 Plasma/App/indicator/KCM 等 GUI 子目录已移除。
2. `plugins/CMakeLists.txt`：恢复上游插件列表；`mmtelephony` 在
   `KF6::ModemManagerQt` 可用时自动启用。
3. `core/CMakeLists.txt` + `core/ddenotification.*`：DTK 通知桥，替换核心和
   插件中的 KNotification 使用。
4. `plugins/notifications`：通知动作、默认动作、图标和回复入口改用
   `DdeNotification`；移除 X11 startup ID 逻辑。
5. `plugins/telephony`、`share`、`sftp`：改用 `DdeNotification`；移除对
   KNotification、KIO OpenUrlJob、Dolphin Places 和 KService 的依赖。
6. `plugins/clipboard`、`sendnotifications`、`mousepad`：分别迁移到 Qt
   QClipboard、DTK DIconTheme 和 Qt QSettings。
7. `core/device.cpp`、`interfaces/pluginmodel.{h,cpp}`：插件启用状态读写从
   KConfig 改为 QSettings，保留 `Plugins/<plugin>Enabled` 的文件键。
8. `plugins/battery/batteryplugin.{h,cpp}`：保留从较新 KDE Connect 回移的
   `hasBattery`、`iconName` D-Bus 属性，DDE 小组件仍用它们显示电量。
9. 应用 Debian `kdeconnect` 25.04.2-1+deb13u1 的
   `check-that-device-id-doesnt-change-during-handshake.patch`。
10. 构建和安装脚本：
    `scripts/build-deepin.sh`、`scripts/package-deb.sh`、
    `scripts/gen-depends.py`。旧的用户级安装脚本只保留作调试用途。
11. 新增 `settings/`：DTK 设置应用 `ddeconnect-settings`，提供与主 KCM 和六个
    插件配置 KCM 等价的功能，界面使用 DTK 标准布局与控件；删除插件 KCM 配置
    源码、`kcm`/`kcmplugin` 目标、KF6 KCMUtils/ConfigWidgets 查找、插件 metadata
    中的 `X-KDE-ConfigModule` 引用及不再使用的上游 GUI 前端目录。配对通知的 Open
    动作改为启动这个应用。

## 与 DDE 小组件的接口

DDE 小组件当前使用下面这些 ddeconnect D-Bus 接口：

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

`battery.hasBattery` 是本实现回移的属性。后端现在还会加载其余设备插件，
`device.supportedPlugins` 可列出它们，对端设备据此识别能力。设备展开区按能力
继续使用 `/share`、`/clipboard`、`/sftp`、`/remotecommands`、`/mprisremote`
和 `/remotekeyboard` 子接口；`ddeconnect-cli` 和完整 D-Bus 接口仍可用于诊断。

## 小组件原生 QML 桥

`org.ddeconnect` 桌面组件的 QML 通过 `DdeConnectBackend` 模块读取上述
D-Bus 接口。这一 Qt QML 桥的 C++ 源码、插件注册、构建脚本和 mock 测试在
本仓库的 `widgets-backend/`；组件的 `org.ddeconnect/backend/` 只保留 `qmldir`，
`libddeconnectbackend.so` 由顶层 CMake 构建，并随 ddeconnect 包安装到
`/usr/share/dde-shell/org.ddeconnect/backend/`。

当 `org.ddeconnect` 尚未注册时，桥会请求 D-Bus 激活；因此即使登录早期
daemon 还未由 XDG 自启动拉起，小组件也会通过 D-Bus 自动启动它。

## 设备兼容性

为与 KDE Connect 设备互通，设备协议层的以下标识保留 KDE Connect 原文：

- mDNS 服务类型 `_kdeconnect._udp`
- KDE Connect 数据包类型 `kdeconnect.*`
- 设备插件 ID（如 `kdeconnect_battery`、`kdeconnect_ping`）

DDE 本地服务使用 `org.ddeconnect`，不占用 `org.kde.kdeconnect`。

## 构建依赖（Deepin 27）

当前 Deepin 27 构建环境已验证以下依赖（PulseAudioQt 默认开启）：

```bash
sudo apt-get install -y --no-install-recommends \
  cmake ninja-build g++ pkg-config gettext extra-cmake-modules \
  qt6-base-dev qt6-tools-dev qt6-tools-dev-tools qt6-declarative-dev \
  qt6-multimedia-dev qt6-wayland-dev libwayland-dev wayland-protocols \
  libdtk6core-dev libdtk6gui-dev libdtk6widget-dev \
  libkf6coreaddons-dev libkf6i18n-dev libkf6dbusaddons-dev \
  libkf6solid-dev libkf6pulseaudioqt-dev \
  libssl-dev libdbus-1-dev libxkbcommon-dev libfakekey-dev libxtst-dev \
  libmm-glib-dev
```

- `KF6ModemManagerQt` 在 Deepin 27 当前源中不可用；提供该开发包后
  `mmtelephony` 会自动加入构建。
- 上述列表中的 Qt Quick/QML、PulseAudioQt 等开发包用于完整插件与设置应用
  构建；仅构建 CLI/daemon 核心时它们仍由顶层 CMake 的完整配置检查。

## 构建

```bash
./scripts/build-deepin.sh
```

默认 `BUILD_TYPE=Release`，安装前缀 `/usr`，库目录
`lib/x86_64-linux-gnu`。构建产物在 `build/bin/`。

## 标准安装（系统包）

ddeconnect 的标准安装方式是系统 `.deb`。不要同时保留旧的用户级 daemon，
否则会遮蔽系统 D-Bus 服务和自动启动文件。

```bash
./scripts/package-deb.sh
sudo apt install ./dist/ddeconnect_25.04.2-dde2_amd64.deb
```

系统包安装：

- `/usr/bin/ddeconnectd`、`/usr/bin/ddeconnect-cli`、`/usr/bin/ddeconnect-settings`
- `/usr/share/applications/org.ddeconnect-settings.desktop`
- `/usr/share/dbus-1/services/org.ddeconnect.service`
- `/etc/xdg/autostart/org.ddeconnect.daemon.desktop`
- `/usr/share/dde-shell/org.ddeconnect/`（桌面组件及其原生 QML 后端）
- 设备插件、D-Bus 接口和文档

`org.ddeconnect.service` 允许 D-Bus 按需激活 `ddeconnectd`；XDG 自启动文件
用于登录时立即启动。系统包与 KDE Connect 发行包互斥，避免两套使用同一设备
协议的 daemon 同时运行。

如果之前运行过用户级安装脚本，请先用脚本卸载旧的用户级服务、包装器和库目录，
再安装系统包。

## DDE 桌面组件

后端只提供 D-Bus 和设备协议；DDE 前端是 `org.ddeconnect` 组件，随 ddeconnect
包安装到系统级目录 `/usr/share/dde-shell/org.ddeconnect`，其中包含已构建的
`backend/libddeconnectbackend.so`。dde-plugin-manager 会把系统级组件识别为
软件包提供的组件；在卡片上点击“卸载”时只提示“这个插件由软件包提供，请删除
软件包。”，不会删除组件目录。也可以继续用管理器的“新插件”把组件包安装到
用户级目录 `~/.local/share/dde-shell/org.ddeconnect`。

`org.ddeconnect` 组件自身可以通过 DTK `DSettingsDialog` 显示小组件设置（显示
离线设备、显示移动网络等）。设备列表、配对与插件配置由独立的 DTK 设置应用
`ddeconnect-settings` 提供，不再通过 KDE 的插件配置 KCM 入口。

## 配对和前端

点击设备条目会在当前设备列表中原地展开该设备，不跳转到整页或二级页面。设备
标题行显示设备名、在线状态、电量和移动网络；展开区按对端能力直接提供
**内联媒体控制、通知、远程输入、运行命令、演示遥控、音量控制、锁定/解锁、
查找此设备、发送剪贴板、分享文件/文本、浏览文件**等能力。
通知、音量、演示遥控和分享文本使用独立窗口；分享文件使用文件选择窗口。
设备离线时条目显示为不可用。

展开区会首先显示媒体状态；没有媒体时不显示媒体区域。

小组件的设备状态由 D-Bus 信号驱动更新，不使用周期轮询；媒体播放进度变化
不会触发设备列表重载。

设备与插件配置由独立的 DTK 设置应用 `ddeconnect-settings` 提供，可从应用菜单
启动，也可由配对通知的 Open 动作直接打开指定设备：
`ddeconnect-settings --args <设备ID>[:<插件ID>]`。

小组件内还没有配对界面、SMS 会话、联系人和通知中心。配对可以使用
`ddeconnect-settings` 的设备界面，或先用 CLI：

```bash
ddeconnect-cli -l
ddeconnect-cli -d <设备ID> --pair
```

在手机/另一端确认配对请求即可。守护进程在收到配对请求时也会通过 DDE 通知
提供接受/拒绝动作；命令行没有单独的“accept”参数。

## 验证记录

- 在 Deepin 27 上完成完整 Release 构建，`build/bin/ddeconnect/` 下生成
  28 个设备插件，`build/bin/ddeconnect-settings` 生成 DTK 设置应用；系统包
  重装后 `/usr/lib/x86_64-linux-gnu/qt6/plugins/ddeconnect/` 中只有 28 个
  设备插件，`/usr/bin/ddeconnect-settings` 和桌面入口已安装；包内不再有
  `ddeconnect/kcms` 目录、插件配置 KCM 或 KCMUtils 依赖。
- 设置应用在会话中启动后注册 `org.ddeconnect.Settings` 单实例服务；再次带
  `--args <设备ID>[:<插件ID>]` 启动会把请求转发给已有实例，六个插件配置页
  均能在 DTK 对话框中打开。界面控件使用 DTK 类型，KCM 构建图已移除。设备
  列表和插件列表使用 DTK 标准 `DListView`/`DStandardItem`/`DViewItemAction`，
  窗口使用 `DMainWindow` 标题栏与侧栏；窗口最小尺寸和初始尺寸由控件与布局的 `minimumSizeHint`/`sizeHint` 自然撑开，不写死像素；列表关闭水平滚动条，侧栏宽度由内容决定；透明背景和侧栏模糊由 `DMainWindow::setSidebarWidget()` 内置的 `WA_TranslucentBackground` 与 `DBlurEffectWidget` 提供，不再额外开关窗口透明属性；主内容页用 `DPalette::Window` 背景保持 Dtk 标准主题底色。
- 对端 KDE Connect 已能识别 Deepin 端的更多设备能力，包括 clipboard、
  notifications、remotecontrol、mousepad、mpriscontrol、telephony 等，而不只
  是早期的 battery/ping/findmyphone。
- 通知迁移到 `DNotifySender` 后，通过 D-Bus 发起通知的调用被 DDE 通知服务
  收到，`org.ddeconnect.daemon` 作为通知应用标识；DDE 通知记录数相应增加。
- 用户实测：在 CachyOS 端触发 Ping 时，Deepin 通过新的
  `DdeNotification`/`DNotifySender` 路径收到通知；CachyOS 桌面通知也能经
  KDE Connect 的 `sendnotifications`/`notifications` 链路转发到 Deepin。
- KNotification、KIconLoader、KSystemClipboard、KIO 与 KCrash 已不再出现在
  Linux 构建路径的设备插件和守护进程中；Qt/KF6 的 D-Bus、插件系统、KJob、
  Solid、PulseAudioQt 等没有 DTK 直接等价物的依赖继续保留。
- 前端桥接已增加设备能力、远程命令、媒体和远程输入状态，以及分享、剪贴板、
  文件、命令、媒体和远程键盘动作；同时增加基于 DTK `DIconTheme` 的 QML 图标
  提供器。设备条目使用原地展开布局，媒体在展开区内直接显示；管理器重载后没有
  QML 启动错误。
- 系统包安装后 `ddeconnectd` 可由 D-Bus 激活；`org.ddeconnect` 小组件在
  daemon 停止后也会请求 D-Bus 激活。
- `ddeconnect 25.04.2-dde2` 系统包已包含
  `/usr/share/dde-shell/org.ddeconnect/`（含构建出的
  `backend/libddeconnectbackend.so`）；`dde-plugin-manager 1.0.12` 能识别该
  系统级组件，点击“卸载”提示“这个插件由软件包提供，请删除软件包。”，不会删除
  插件目录。移走原有用户级组件副本后，新的实例由常驻宿主
  `org.deepin.ds.widgetshost` 从系统路径加载后端，不再为每个实例单独启动
  `dde-shell -p org.ddeconnect`。
- 使用真实联调数据和 DDE 小组件的 QML 离屏渲染，确认前端显示设备、电量、
  按钮（见 `docs/deepin-27-widget.png`）；截图标题使用 ddeconnect 产品名。
- 旧 `~/.config/kdeconnect` 复制/迁移到 `~/.config/ddeconnect`，
  配对证书与 trusted devices 保留，设备 `LP21` 保持配对。

## 已知限制

- `mmtelephony` 未构建：Deepin 27 当前缺少 `KF6ModemManagerQt` 开发包。
- DDE 小组件已增加设备条目的原地展开、内联媒体控制、设备通知、远程输入、
  远程命令、演示遥控、音量控制、锁定/解锁、查找设备、发送剪贴板、分享、浏览
  文件；SMS 会话和联系人仍未接入小组件。操作条目按对端
  `supportedPlugins` 显示。
- 小组件没有配对 UI；可使用独立的 `ddeconnect-settings` 设置应用配对，或通过
  CLI、D-Bus 方法和通知中的接受/拒绝动作。
- 桌面通知发送插件 `sendnotifications` 按上游默认关闭；需要先在
  `ddeconnect-settings` 中启用它，才能把 DDE 通知发到对端。
- 基于 KDE Connect 25.04.2；较新版本才有的部分设备属性（例如
  `activeProviderNames`）未回移。
- 不包含 `data/` 下的文件管理器集成项（例如“通过 ddeconnect 发送”菜单）；
  DDE 前端由 `org.ddeconnect` 小组件负责。

## 许可证

上游 KDE Connect 代码的许可证逐文件标注，同时见 `LICENSES/`。本实现的修改
沿用上游相应文件的许可证；本实现新增的 `scripts/` 脚本、`core/ddenotification.*`
和说明文档按 GPL-2.0-or-later 提供。打包时随附完整许可证文本。
