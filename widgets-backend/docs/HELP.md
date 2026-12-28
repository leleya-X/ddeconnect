# KDE Connect 桌面小组件帮助

这个小组件把 KDE Connect 的已配对设备显示在 DDE 桌面上。它读取的是 KDE Connect
守护进程的 D-Bus 接口，不是重新实现连接协议。

## 前提

1. 系统已安装 KDE Connect，并且 `kdeconnectd` 正在运行。
2. 已经在 KDE Connect 中完成了设备配对。

如果小组件显示 **KDE Connect 未运行**，请先启动 KDE Connect。可以用下面的命令确认
守护进程提供的会话总线服务：

```bash
gdbus call --session --dest org.kde.kdeconnect \
  --object-path /modules/kdeconnect \
  --method org.kde.kdeconnect.daemon.devices false true
```

## 添加小组件

1. 打开小组件管理器（桌面右键 → **编辑小组件**，或启动器中的小组件管理器）。
2. 点击 **新插件**，选择 `org.example.kdeconnect-<版本>.tar.gz` 或 `.zip`。
3. 管理器卡片中会出现 **KDE Connect**，把卡片拖到桌面。

也可以解包插件压缩包后执行：

```bash
./install.sh
./install.sh --system   # 需要 root
```

## 操作

- **在线 / 离线**：显示设备当前是否可访问。
- **电量**：来自 KDE Connect 的 `battery` 插件；充电中会显示“充电中”。
- **移动网络**：来自 `connectivity_report` 插件，显示网络类型和 0–4 的信号强度。
- **Ping**：调用设备的 `ping` 插件。
- **响铃**：调用设备的 `findmyphone` 插件。

只有在线设备才显示操作按钮。Ping/响铃失败时，小组件底部会显示提示，详细错误写入
启动该实例的日志。

## 配置

在管理器的编辑模式中点击 **配置KDE Connect**：

- **显示离线设备**：默认开启；关闭后隐藏离线设备，列表中只保留在线设备。
- **显示移动网络**：默认开启；关闭后不显示网络类型和信号强度。

设置按实例保存；同一个小节可以有多个实例，彼此独立。

## 编辑与布局

小组件的拖动、缩放、位置保存由小组件管理器完成。在管理器编辑模式中拖动四边/四角
可以调整尺寸；拖到桌面上的位置由管理器写入实例状态文件。

## 卸载

在管理器卡片右上角点击卸载，或执行：

```bash
./uninstall.sh
sudo ./uninstall.sh --system
```

## 已知限制

- 不提供配对界面；请在 KDE Connect 中配对。
- 不镜像手机通知、不传文件、不显示短信或媒体控制。
- 需要 KDE Connect 守护进程正在运行；插件不会自动启动它。
- 原生 QML 后端是平台相关的，本包为 x86_64 构建。
