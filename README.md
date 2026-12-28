# ddeconnect

ddeconnect 是 KDE Connect 在 DDE 桌面上的实现，可与 KDE Connect 设备互相兼容。
设备端继续使用 KDE Connect 设备协议；ddeconnect 自己的包、命令、服务、D-Bus 和配置
使用 ddeconnect 标识。

## 组件

- 后端守护进程：`ddeconnectd`
- 配对/管理 CLI：`ddeconnect-cli`
- 本地 D-Bus：`org.ddeconnect`，对象路径 `/modules/ddeconnect`
- 配置目录：`~/.config/ddeconnect`（首次启动会迁移旧的 `~/.config/kdeconnect`）
- DDE 桌面组件：`org.ddeconnect`，源码在 `dde-desktop-widgets` 仓库
- 后端原生 QML 桥源码：`widgets-backend/`

## 设备兼容性

为了与 KDE Connect 设备互相兼容，以下协议层标识保留 KDE Connect 原文：

- mDNS 服务类型 `_kdeconnect._udp`
- KDE Connect 数据包类型 `kdeconnect.*`
- 设备插件 ID（如 `kdeconnect_battery`、`kdeconnect_ping`）

这些标识只用于设备协议；DDE 本地服务使用 `org.ddeconnect`。

## 构建与安装

详细依赖、裁剪范围、构建、用户级和系统级安装说明见 [DDE-PORT.md](DDE-PORT.md)。

```bash
./scripts/build-deepin.sh
./scripts/install-user.sh
./scripts/package-deb.sh
```

## 上游与许可证

本实现以 KDE Connect 25.04.2 和 Debian 的相应安全补丁为基础。上游代码版权归
KDE Connect 贡献者，许可证逐文件标注，完整文本见 `LICENSES/`。本仓库新增脚本
和说明文档按 GPL-2.0-or-later 提供。
