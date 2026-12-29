// SPDX-License-Identifier: MIT
#include "ddeconnectbridge.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusError>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QDebug>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMetaType>
#include <QPoint>
#include <QTimer>
#include <QUrl>
#include <QtGlobal>

#include <algorithm>

namespace {

const QString kService = QStringLiteral("org.ddeconnect");
const QString kDaemonPath = QStringLiteral("/modules/ddeconnect");
const QString kDaemonInterface = QStringLiteral("org.ddeconnect.daemon");
const QString kDevicePathPrefix = QStringLiteral("/modules/ddeconnect/devices/");
const QString kDeviceInterface = QStringLiteral("org.ddeconnect.device");
const QString kPropertiesInterface = QStringLiteral("org.freedesktop.DBus.Properties");

constexpr int kRefreshDelayMs = 150;
constexpr int kCallTimeoutMs = 800;
constexpr int kActionTimeoutMs = 3000;

QStringList toStringList(const QVariant &value)
{
    return qdbus_cast<QStringList>(value);
}

} // namespace

DdeConnectBridge::DdeConnectBridge(QObject *parent)
    : QObject(parent)
    , m_refreshTimer(new QTimer(this))
{
    m_refreshTimer->setInterval(kRefreshDelayMs);
    m_refreshTimer->setSingleShot(true);
    connect(m_refreshTimer, &QTimer::timeout, this, &DdeConnectBridge::refresh);

    m_serviceWatcher = new QDBusServiceWatcher(
            kService, QDBusConnection::sessionBus(),
            QDBusServiceWatcher::WatchForRegistration
                    | QDBusServiceWatcher::WatchForUnregistration,
            this);
    connect(m_serviceWatcher, &QDBusServiceWatcher::serviceRegistered, this,
            [this]() {
                if (!m_subscribed)
                    installSubscriptions();
                scheduleRefresh();
            });
    connect(m_serviceWatcher, &QDBusServiceWatcher::serviceUnregistered, this,
            [this]() { scheduleRefresh(); });

    QDBusConnectionInterface *busInterface = QDBusConnection::sessionBus().interface();
    if (busInterface && busInterface->isServiceRegistered(kService).value())
        installSubscriptions();
}

void DdeConnectBridge::setActive(bool active)
{
    if (m_active == active)
        return;

    m_active = active;
    Q_EMIT activeChanged();

    if (m_active) {
        if (!m_subscribed)
            installSubscriptions();
        refresh();
    } else {
        m_refreshTimer->stop();
        m_reportedUnavailable = false;
        setDevices({});
        setAvailable(false);
        setReady(false);
    }
}

void DdeConnectBridge::installSubscriptions()
{
    if (m_subscribed)
        return;

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;

    bool ok = true;
    auto add = [&](const QString &path, const QString &interfaceName,
                   const char *signalName, const char *slot) {
        if (!bus.connect(kService, path, interfaceName,
                         QString::fromLatin1(signalName), this, slot)) {
            ok = false;
            qWarning().noquote()
                    << "ddeconnect-bridge: cannot subscribe to"
                    << interfaceName << signalName;
        }
    };

    const QString anyDevicePath;
    add(kDaemonPath, kDaemonInterface,
        "deviceListChanged", SLOT(onAnySignal()));
    add(kDaemonPath, kDaemonInterface,
        "deviceAdded", SLOT(onStringSignal(QString)));
    add(kDaemonPath, kDaemonInterface,
        "deviceRemoved", SLOT(onStringSignal(QString)));
    add(kDaemonPath, kDaemonInterface,
        "deviceVisibilityChanged", SLOT(onStringBoolSignal(QString,bool)));

    add(anyDevicePath, kDeviceInterface,
        "nameChanged", SLOT(onStringSignal(QString)));
    add(anyDevicePath, kDeviceInterface,
        "pairStateChanged", SLOT(onIntSignal(int)));
    add(anyDevicePath, kDeviceInterface,
        "reachableChanged", SLOT(onBoolSignal(bool)));
    add(anyDevicePath, kDeviceInterface,
        "pluginsChanged", SLOT(onAnySignal()));
    add(anyDevicePath, kDeviceInterface,
        "statusIconNameChanged", SLOT(onAnySignal()));
    add(anyDevicePath, kDeviceInterface,
        "typeChanged", SLOT(onStringSignal(QString)));

    add(anyDevicePath, QStringLiteral("org.ddeconnect.device.battery"),
        "refreshed", SLOT(onBoolIntSignal(bool,int)));
    add(anyDevicePath, QStringLiteral("org.ddeconnect.device.connectivity_report"),
        "refreshed", SLOT(onStringIntSignal(QString,int)));
    add(anyDevicePath, QStringLiteral("org.ddeconnect.device.lockdevice"),
        "lockedChanged", SLOT(onBoolSignal(bool)));
    add(anyDevicePath, QStringLiteral("org.ddeconnect.device.mprisremote"),
        "stateChanged", SLOT(onAnySignal()));
    add(anyDevicePath, QStringLiteral("org.ddeconnect.device.notifications"),
        "allNotificationsRemoved", SLOT(onAnySignal()));
    add(anyDevicePath, QStringLiteral("org.ddeconnect.device.notifications"),
        "notificationPosted", SLOT(onStringSignal(QString)));
    add(anyDevicePath, QStringLiteral("org.ddeconnect.device.notifications"),
        "notificationRemoved", SLOT(onStringSignal(QString)));
    add(anyDevicePath, QStringLiteral("org.ddeconnect.device.notifications"),
        "notificationUpdated", SLOT(onStringSignal(QString)));
    add(anyDevicePath, QStringLiteral("org.ddeconnect.device.remotecommands"),
        "commandsChanged", SLOT(onByteArraySignal(QByteArray)));
    add(anyDevicePath, QStringLiteral("org.ddeconnect.device.remotekeyboard"),
        "remoteStateChanged", SLOT(onBoolSignal(bool)));
    add(anyDevicePath, QStringLiteral("org.ddeconnect.device.remotesystemvolume"),
        "sinksChanged", SLOT(onAnySignal()));
    add(anyDevicePath, QStringLiteral("org.ddeconnect.device.remotesystemvolume"),
        "mutedChanged", SLOT(onStringBoolSignal(QString,bool)));
    add(anyDevicePath, QStringLiteral("org.ddeconnect.device.remotesystemvolume"),
        "volumeChanged", SLOT(onStringIntSignal(QString,int)));

    m_subscribed = ok;
}

void DdeConnectBridge::scheduleRefresh()
{
    if (!m_active)
        return;
    m_refreshTimer->start();
}

void DdeConnectBridge::onAnySignal()
{
    scheduleRefresh();
}

void DdeConnectBridge::onStringSignal(const QString &)
{
    scheduleRefresh();
}

void DdeConnectBridge::onBoolSignal(bool)
{
    scheduleRefresh();
}

void DdeConnectBridge::onIntSignal(int)
{
    scheduleRefresh();
}

void DdeConnectBridge::onStringBoolSignal(const QString &, bool)
{
    scheduleRefresh();
}

void DdeConnectBridge::onStringIntSignal(const QString &, int)
{
    scheduleRefresh();
}

void DdeConnectBridge::onBoolIntSignal(bool, int)
{
    scheduleRefresh();
}

void DdeConnectBridge::onByteArraySignal(const QByteArray &)
{
    scheduleRefresh();
}

void DdeConnectBridge::refresh()
{
    if (!m_active)
        return;

    QDBusConnectionInterface *busInterface = QDBusConnection::sessionBus().interface();
    const bool registered = busInterface
            && busInterface->isServiceRegistered(kService).value();

    if (!registered) {
        if (busInterface) {
            // A login session may reach the widget before XDG autostart has
            // started the daemon. Ask D-Bus to activate it; service
            // registration triggers the next refresh.
            QDBusMessage activationRequest = QDBusMessage::createMethodCall(
                    QStringLiteral("org.freedesktop.DBus"),
                    QStringLiteral("/org/freedesktop/DBus"),
                    QStringLiteral("org.freedesktop.DBus"),
                    QStringLiteral("StartServiceByName"));
            activationRequest << kService << quint32(0);
            const QDBusMessage activationReply = QDBusConnection::sessionBus().call(
                    activationRequest, QDBus::Block, 1000);
            if (activationReply.type() != QDBusMessage::ReplyMessage) {
                if (!m_reportedUnavailable) {
                    qWarning().noquote() << "ddeconnect-bridge: cannot activate" << kService
                                         << activationReply.errorName()
                                         << activationReply.errorMessage();
                    m_reportedUnavailable = true;
                }
            } else if (!m_reportedUnavailable) {
                qInfo().noquote() << "ddeconnect-bridge: requested D-Bus activation of"
                                  << kService;
                m_reportedUnavailable = true;
            }
        } else if (!m_reportedUnavailable) {
            qWarning().noquote()
                    << "ddeconnect-bridge: no D-Bus session bus available";
            m_reportedUnavailable = true;
        }
        setDevices({});
        setAvailable(false);
        setReady(true);
        return;
    }

    const QDBusMessage reply = callBlocking(kDaemonPath, kDaemonInterface,
                                            QStringLiteral("devices"),
                                            QVariantList{false, true});
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        if (!m_reportedUnavailable) {
            qWarning().noquote() << "ddeconnect-bridge: cannot list devices:"
                                 << reply.errorName() << reply.errorMessage();
            m_reportedUnavailable = true;
        }
        setDevices({});
        setAvailable(false);
        setReady(true);
        return;
    }

    m_reportedUnavailable = false;
    const QStringList ids = qdbus_cast<QStringList>(reply.arguments().constFirst());
    setDevices(buildDevices(ids));
    setAvailable(true);
    setReady(true);
}

QVariantMap DdeConnectBridge::readProperties(const QString &path,
                                              const QString &interfaceName) const
{
    const QDBusMessage reply = callBlocking(path, kPropertiesInterface,
                                            QStringLiteral("GetAll"),
                                            QVariantList{interfaceName});
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return {};
    return qdbus_cast<QVariantMap>(reply.arguments().constFirst());
}

QVariantList DdeConnectBridge::buildDevices(const QStringList &ids) const
{
    QVariantList result;

    for (const QString &id : ids) {
        const QString path = kDevicePathPrefix + id;
        const QVariantMap properties = readProperties(path, kDeviceInterface);
        if (properties.isEmpty())
            continue;
        if (properties.contains(QStringLiteral("isPaired"))
                && !properties.value(QStringLiteral("isPaired")).toBool()) {
            continue;
        }

        const bool reachable = properties.value(QStringLiteral("isReachable")).toBool();
        const QString title = properties.value(QStringLiteral("name")).toString();
        const QStringList supportedPlugins =
                toStringList(properties.value(QStringLiteral("supportedPlugins")));

        QVariantMap device;
        device.insert(QStringLiteral("deviceId"), id);
        device.insert(QStringLiteral("name"), title.isEmpty() ? id : title);
        device.insert(QStringLiteral("type"),
                      properties.value(QStringLiteral("type")).toString());
        device.insert(QStringLiteral("reachable"), reachable);
        device.insert(QStringLiteral("providers"),
                      toStringList(properties.value(QStringLiteral("activeProviderNames"))));
        device.insert(QStringLiteral("supportedPlugins"), supportedPlugins);
        device.insert(QStringLiteral("hasBattery"), false);
        device.insert(QStringLiteral("batteryCharge"), -1);
        device.insert(QStringLiteral("batteryCharging"), false);
        device.insert(QStringLiteral("hasNetwork"), false);
        device.insert(QStringLiteral("networkType"), QString());
        device.insert(QStringLiteral("signalStrength"), -1);
        device.insert(QStringLiteral("hasPing"),
                      supportedPlugins.contains(QStringLiteral("kdeconnect_ping")));
        device.insert(QStringLiteral("hasFindMyPhone"),
                      supportedPlugins.contains(QStringLiteral("kdeconnect_findmyphone")));
        device.insert(QStringLiteral("remoteCommands"), QVariantList());
        device.insert(QStringLiteral("mprisRemote"), QVariantMap());
        device.insert(QStringLiteral("remoteInputAvailable"), false);
        device.insert(QStringLiteral("remoteInputActive"), false);
        device.insert(QStringLiteral("isLocked"), false);
        device.insert(QStringLiteral("lockSupported"), false);
        device.insert(QStringLiteral("notifications"), QVariantList());
        device.insert(QStringLiteral("sinks"), QVariantList());
        device.insert(QStringLiteral("virtualMonitorAvailable"), false);
        device.insert(QStringLiteral("virtualMonitorVncClient"), false);

        if (reachable && supportedPlugins.contains(QStringLiteral("kdeconnect_remotecommands"))) {
            const QVariantMap commands = readProperties(
                    path + QStringLiteral("/remotecommands"),
                    QStringLiteral("org.ddeconnect.device.remotecommands"));
            device.insert(QStringLiteral("remoteCommands"),
                          parseRemoteCommands(commands.value(QStringLiteral("commands"))));
        }

        if (reachable && supportedPlugins.contains(QStringLiteral("kdeconnect_mprisremote"))) {
            QVariantMap mpris = readProperties(
                    path + QStringLiteral("/mprisremote"),
                    QStringLiteral("org.ddeconnect.device.mprisremote"));
            // Position changes continuously while playing. It is not displayed
            // by the inline widget control, but including it here would make
            // the whole device list reload on every bridge refresh.
            mpris.remove(QStringLiteral("position"));
            device.insert(QStringLiteral("mprisRemote"), mpris);
        }

        if (reachable && supportedPlugins.contains(QStringLiteral("kdeconnect_lockdevice"))) {
            const QVariantMap lock = readProperties(
                    path + QStringLiteral("/lockdevice"),
                    QStringLiteral("org.ddeconnect.device.lockdevice"));
            if (!lock.isEmpty()) {
                device.insert(QStringLiteral("lockSupported"), true);
                device.insert(QStringLiteral("isLocked"),
                              lock.value(QStringLiteral("isLocked")).toBool());
            }
        }

        if (reachable && supportedPlugins.contains(QStringLiteral("kdeconnect_notifications"))) {
            device.insert(QStringLiteral("notifications"), parseNotifications(path));
        }

        if (reachable && supportedPlugins.contains(QStringLiteral("kdeconnect_remotesystemvolume"))) {
            const QVariantMap volume = readProperties(
                    path + QStringLiteral("/remotesystemvolume"),
                    QStringLiteral("org.ddeconnect.device.remotesystemvolume"));
            if (!volume.isEmpty()) {
                device.insert(QStringLiteral("sinks"),
                              parseSinks(volume.value(QStringLiteral("sinks"))));
            }
        }

        if (reachable && supportedPlugins.contains(QStringLiteral("kdeconnect_virtualmonitor"))) {
            const QVariantMap monitor = readProperties(
                    path + QStringLiteral("/virtualmonitor"),
                    QStringLiteral("org.ddeconnect.device.virtualmonitor"));
            if (!monitor.isEmpty()) {
                device.insert(QStringLiteral("virtualMonitorAvailable"),
                              monitor.value(QStringLiteral("isVirtualMonitorAvailable")).toBool());
                device.insert(QStringLiteral("virtualMonitorVncClient"),
                              monitor.value(QStringLiteral("hasRemoteVncClient")).toBool());
            }
        }

        if (reachable
                && supportedPlugins.contains(QStringLiteral("kdeconnect_remotekeyboard"))
                && supportedPlugins.contains(QStringLiteral("kdeconnect_mousepad"))) {
            const QVariantMap remoteKeyboard = readProperties(
                    path + QStringLiteral("/remotekeyboard"),
                    QStringLiteral("org.ddeconnect.device.remotekeyboard"));
            if (!remoteKeyboard.isEmpty()) {
                device.insert(QStringLiteral("remoteInputAvailable"), true);
                device.insert(QStringLiteral("remoteInputActive"),
                              remoteKeyboard.value(QStringLiteral("remoteState")).toBool());
            }
        }

        if (reachable && supportedPlugins.contains(QStringLiteral("kdeconnect_battery"))) {
            const QVariantMap battery = readProperties(
                    path + QStringLiteral("/battery"),
                    QStringLiteral("org.ddeconnect.device.battery"));
            if (!battery.isEmpty()
                    && battery.value(QStringLiteral("hasBattery")).toBool()
                    && battery.contains(QStringLiteral("charge"))) {
                device.insert(QStringLiteral("hasBattery"), true);
                device.insert(QStringLiteral("batteryCharge"),
                              qBound(0, battery.value(QStringLiteral("charge")).toInt(), 100));
                device.insert(QStringLiteral("batteryCharging"),
                              battery.value(QStringLiteral("isCharging")).toBool());
            }
        }

        if (reachable
                && supportedPlugins.contains(QStringLiteral("kdeconnect_connectivity_report"))) {
            const QVariantMap connectivity = readProperties(
                    path + QStringLiteral("/connectivity_report"),
                    QStringLiteral("org.ddeconnect.device.connectivity_report"));
            if (!connectivity.isEmpty()) {
                const QString networkType =
                        connectivity.value(QStringLiteral("cellularNetworkType")).toString();
                const int strength = connectivity.contains(
                            QStringLiteral("cellularNetworkStrength"))
                        ? connectivity.value(
                                  QStringLiteral("cellularNetworkStrength")).toInt()
                        : -1;
                if (!networkType.isEmpty() || strength >= 0) {
                    device.insert(QStringLiteral("hasNetwork"), true);
                    device.insert(QStringLiteral("networkType"), networkType);
                    device.insert(QStringLiteral("signalStrength"), strength);
                }
            }
        }

        result.append(device);
    }

    std::sort(result.begin(), result.end(),
              [](const QVariant &lhs, const QVariant &rhs) {
                  const QVariantMap left = lhs.toMap();
                  const QVariantMap right = rhs.toMap();
                  const bool leftReachable = left.value(QStringLiteral("reachable")).toBool();
                  const bool rightReachable = right.value(QStringLiteral("reachable")).toBool();
                  if (leftReachable != rightReachable)
                      return leftReachable;
                  const int nameOrder = QString::localeAwareCompare(
                              left.value(QStringLiteral("name")).toString(),
                              right.value(QStringLiteral("name")).toString());
                  if (nameOrder != 0)
                      return nameOrder < 0;
                  return left.value(QStringLiteral("deviceId")).toString()
                          < right.value(QStringLiteral("deviceId")).toString();
              });

    return result;
}

QDBusMessage DdeConnectBridge::callBlocking(const QString &path,
                                            const QString &interfaceName,
                                            const QString &method,
                                            const QVariantList &arguments) const
{
    QDBusMessage message = QDBusMessage::createMethodCall(kService, path, interfaceName, method);
    message.setArguments(arguments);
    message.setAutoStartService(false);
    return QDBusConnection::sessionBus().call(message, QDBus::Block, kCallTimeoutMs);
}

void DdeConnectBridge::ping(const QString &deviceId, const QString &deviceName)
{
    runAction(true, deviceId, deviceName);
}

void DdeConnectBridge::ring(const QString &deviceId, const QString &deviceName)
{
    runAction(false, deviceId, deviceName);
}

void DdeConnectBridge::shareFiles(const QString &deviceId, const QStringList &fileUrls)
{
    if (fileUrls.isEmpty())
        return;
    const QString name = deviceName(deviceId);
    QVariantList arguments;
    arguments << fileUrls;
    invokeAction(deviceId, QStringLiteral("/share"),
                 QStringLiteral("org.ddeconnect.device.share"), QStringLiteral("shareUrls"),
                 arguments, tr("已分享到 %1").arg(name), tr("分享到 %1 失败").arg(name));
}

void DdeConnectBridge::chooseAndShareFiles(const QString &deviceId)
{
    // 让平台提供原生文件选择器（DDE/DTK），不要强制 Qt 自绘对话框。
    const QStringList files = QFileDialog::getOpenFileNames(nullptr, tr("选择要分享的文件"));
    if (files.isEmpty())
        return;

    QStringList urls;
    for (const QString &file : files)
        urls << QUrl::fromLocalFile(file).toString();
    if (!urls.isEmpty())
        shareFiles(deviceId, urls);
}

void DdeConnectBridge::shareText(const QString &deviceId, const QString &text)
{
    if (text.isEmpty())
        return;
    const QString name = deviceName(deviceId);
    invokeAction(deviceId, QStringLiteral("/share"),
                 QStringLiteral("org.ddeconnect.device.share"), QStringLiteral("shareText"),
                 QVariantList{text}, tr("已分享到 %1").arg(name), tr("分享到 %1 失败").arg(name));
}

void DdeConnectBridge::shareUrl(const QString &deviceId, const QString &url)
{
    const QString normalized = url.trimmed();
    if (normalized.isEmpty())
        return;
    QUrl parsed = QUrl::fromUserInput(normalized);
    if (!parsed.isValid() || parsed.toString().isEmpty()) {
        Q_EMIT actionMessage(tr("链接无效"), false);
        return;
    }
    const QString name = deviceName(deviceId);
    invokeAction(deviceId, QStringLiteral("/share"),
                 QStringLiteral("org.ddeconnect.device.share"), QStringLiteral("shareUrl"),
                 QVariantList{parsed.toString()}, tr("已分享到 %1").arg(name),
                 tr("分享到 %1 失败").arg(name));
}

void DdeConnectBridge::sendClipboard(const QString &deviceId)
{
    const QString name = deviceName(deviceId);
    invokeAction(deviceId, QStringLiteral("/clipboard"),
                 QStringLiteral("org.ddeconnect.device.clipboard"), QStringLiteral("sendClipboard"),
                 {}, tr("剪贴板已发送到 %1").arg(name), tr("发送剪贴板到 %1 失败").arg(name));
}

void DdeConnectBridge::browseFiles(const QString &deviceId)
{
    const QString name = deviceName(deviceId);
    QDBusMessage message = QDBusMessage::createMethodCall(
            kService, kDevicePathPrefix + deviceId + QStringLiteral("/sftp"),
            QStringLiteral("org.ddeconnect.device.sftp"), QStringLiteral("startBrowsing"));
    message.setAutoStartService(false);
    const QDBusPendingCall pending =
            QDBusConnection::sessionBus().asyncCall(message, 15000);
    auto *watcher = new QDBusPendingCallWatcher(pending, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, name](QDBusPendingCallWatcher *self) {
                const QDBusPendingReply<bool> reply = *self;
                if (reply.isError() || !reply.value()) {
                    qWarning().noquote() << "ddeconnect-bridge: browse files failed:"
                                         << (reply.isError() ? reply.error().message()
                                                             : QStringLiteral("device did not mount"));
                    Q_EMIT actionMessage(tr("无法浏览 %1 的文件").arg(name), false);
                }
                self->deleteLater();
            });
}

void DdeConnectBridge::triggerRemoteCommand(const QString &deviceId, const QString &key)
{
    if (key.isEmpty())
        return;
    invokeAction(deviceId, QStringLiteral("/remotecommands"),
                 QStringLiteral("org.ddeconnect.device.remotecommands"),
                 QStringLiteral("triggerCommand"), QVariantList{key},
                 tr("已发送命令"), tr("发送命令失败"));
}

void DdeConnectBridge::requestRemoteMedia(const QString &deviceId)
{
    if (deviceId.isEmpty())
        return;
    invokeAction(deviceId, QStringLiteral("/mprisremote"),
                 QStringLiteral("org.ddeconnect.device.mprisremote"),
                 QStringLiteral("requestPlayerList"), {}, {}, {}, 1500);
}

void DdeConnectBridge::remoteMediaAction(const QString &deviceId, const QString &action)
{
    if (action.isEmpty())
        return;
    invokeAction(deviceId, QStringLiteral("/mprisremote"),
                 QStringLiteral("org.ddeconnect.device.mprisremote"),
                 QStringLiteral("sendAction"), QVariantList{action}, {},
                 tr("媒体控制失败"), 1500);
}

void DdeConnectBridge::sendRemoteKey(const QString &deviceId, int key, int modifiers,
                                     const QString &text)
{
    QVariantMap keyEvent;
    keyEvent.insert(QStringLiteral("key"), key);
    keyEvent.insert(QStringLiteral("modifiers"), modifiers);
    keyEvent.insert(QStringLiteral("text"), text);
    invokeAction(deviceId, QStringLiteral("/remotekeyboard"),
                 QStringLiteral("org.ddeconnect.device.remotekeyboard"),
                 QStringLiteral("sendQKeyEvent"), QVariantList{keyEvent, true}, {}, {}, 1000);
}

void DdeConnectBridge::sendRemoteKeyPress(const QString &deviceId, const QString &key,
                                          int specialKey)
{
    invokeAction(deviceId, QStringLiteral("/remotekeyboard"),
                 QStringLiteral("org.ddeconnect.device.remotekeyboard"),
                 QStringLiteral("sendKeyPress"),
                 QVariantList{key, specialKey, false, false, false, true},
                 {}, tr("发送演示按键失败"), 1000);
}

QString DdeConnectBridge::deviceName(const QString &deviceId) const
{
    for (const QVariant &value : m_devices) {
        const QVariantMap device = value.toMap();
        if (device.value(QStringLiteral("deviceId")).toString() == deviceId)
            return device.value(QStringLiteral("name")).toString();
    }
    return deviceId;
}

void DdeConnectBridge::invokeAction(const QString &deviceId, const QString &pathSuffix,
                                    const QString &interfaceName, const QString &method,
                                    const QVariantList &arguments,
                                    const QString &successMessage,
                                    const QString &failureMessage, int timeoutMs)
{
    QDBusMessage message = QDBusMessage::createMethodCall(
            kService, kDevicePathPrefix + deviceId + pathSuffix, interfaceName, method);
    message.setArguments(arguments);
    message.setAutoStartService(false);
    const QDBusPendingCall pending =
            QDBusConnection::sessionBus().asyncCall(message, timeoutMs);
    auto *watcher = new QDBusPendingCallWatcher(pending, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, method, successMessage, failureMessage](QDBusPendingCallWatcher *self) {
                if (self->isError()) {
                    qWarning().noquote() << "ddeconnect-bridge:" << method
                                         << "failed:" << self->error().message();
                    if (!failureMessage.isEmpty())
                        Q_EMIT actionMessage(failureMessage, false);
                } else if (!successMessage.isEmpty()) {
                        Q_EMIT actionMessage(successMessage, true);
                }
                self->deleteLater();
            });
}

QVariantList DdeConnectBridge::parseRemoteCommands(const QVariant &value) const
{
    const QByteArray json = value.toByteArray();
    if (json.isEmpty())
        return {};

    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError) {
        qWarning().noquote() << "ddeconnect-bridge: invalid remote command list:"
                             << error.errorString();
        return {};
    }

    QVariantList result;
    if (document.isObject()) {
        const QJsonObject commands = document.object();
        for (auto it = commands.constBegin(); it != commands.constEnd(); ++it) {
            const QJsonObject command = it.value().toObject();
            QVariantMap entry;
            entry.insert(QStringLiteral("key"), it.key());
            entry.insert(QStringLiteral("name"),
                         command.value(QStringLiteral("name")).toString(it.key()));
            entry.insert(QStringLiteral("command"),
                         command.value(QStringLiteral("command")).toString());
            entry.insert(QStringLiteral("icon"),
                         command.value(QStringLiteral("icon")).toString());
            result.append(entry);
        }
    } else if (document.isArray()) {
        const QJsonArray commands = document.array();
        for (int i = 0; i < commands.size(); ++i) {
            const QJsonObject command = commands.at(i).toObject();
            QVariantMap entry;
            entry.insert(QStringLiteral("key"),
                         command.value(QStringLiteral("key")).toString(QString::number(i)));
            entry.insert(QStringLiteral("name"),
                         command.value(QStringLiteral("name")).toString());
            entry.insert(QStringLiteral("command"),
                         command.value(QStringLiteral("command")).toString());
            entry.insert(QStringLiteral("icon"),
                         command.value(QStringLiteral("icon")).toString());
            result.append(entry);
        }
    }
    return result;
}

QVariantList DdeConnectBridge::parseNotifications(const QString &path) const
{
    QVariantList result;
    const QDBusMessage reply = callBlocking(
            path + QStringLiteral("/notifications"),
            QStringLiteral("org.ddeconnect.device.notifications"),
            QStringLiteral("activeNotifications"), {});
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return result;

    const QStringList ids = qdbus_cast<QStringList>(reply.arguments().constFirst());
    for (const QString &id : ids) {
        const QVariantMap properties = readProperties(
                path + QStringLiteral("/notifications/") + id,
                QStringLiteral("org.ddeconnect.device.notifications.notification"));
        if (properties.isEmpty())
            continue;
        QVariantMap notification;
        notification.insert(QStringLiteral("id"), id);
        notification.insert(QStringLiteral("appName"),
                            properties.value(QStringLiteral("appName")).toString());
        notification.insert(QStringLiteral("title"),
                            properties.value(QStringLiteral("title")).toString());
        notification.insert(QStringLiteral("text"),
                            properties.value(QStringLiteral("text")).toString());
        notification.insert(QStringLiteral("dismissable"),
                            properties.value(QStringLiteral("dismissable")).toBool());
        const QString replyId = properties.value(QStringLiteral("replyId")).toString();
        notification.insert(QStringLiteral("replyId"), replyId);
        notification.insert(QStringLiteral("repliable"), !replyId.isEmpty());
        result.append(notification);
    }
    return result;
}

QVariantList DdeConnectBridge::parseSinks(const QVariant &value) const
{
    QByteArray json = value.toByteArray();
    if (json.isEmpty())
        json = value.toString().toUtf8();
    if (json.isEmpty())
        return {};

    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError || !document.isArray())
        return {};

    QVariantList result;
    const QJsonArray sinks = document.array();
    for (const QJsonValue &value : sinks) {
        const QJsonObject sink = value.toObject();
        QVariantMap entry;
        entry.insert(QStringLiteral("name"), sink.value(QStringLiteral("name")).toString());
        entry.insert(QStringLiteral("description"),
                     sink.value(QStringLiteral("description")).toString());
        entry.insert(QStringLiteral("maxVolume"),
                     sink.value(QStringLiteral("maxVolume")).toInt(100));
        entry.insert(QStringLiteral("volume"), sink.value(QStringLiteral("volume")).toInt());
        entry.insert(QStringLiteral("muted"),
                     sink.value(QStringLiteral("muted")).toBool());
        result.append(entry);
    }
    return result;
}

void DdeConnectBridge::setRemoteProperty(const QString &deviceId,
                                         const QString &pathSuffix,
                                         const QString &interfaceName,
                                         const QString &property,
                                         const QVariant &value,
                                         const QString &failureMessage)
{
    QDBusMessage message = QDBusMessage::createMethodCall(
            kService, kDevicePathPrefix + deviceId + pathSuffix,
            kPropertiesInterface, QStringLiteral("Set"));
    message.setArguments({interfaceName, property,
                          QVariant::fromValue(QDBusVariant(value))});
    message.setAutoStartService(false);
    const QDBusPendingCall pending =
            QDBusConnection::sessionBus().asyncCall(message, kActionTimeoutMs);
    auto *watcher = new QDBusPendingCallWatcher(pending, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, failureMessage](QDBusPendingCallWatcher *self) {
                if (self->isError()) {
                    qWarning().noquote() << "ddeconnect-bridge: set property failed:"
                                         << self->error().message();
                    if (!failureMessage.isEmpty())
                        Q_EMIT actionMessage(failureMessage, false);
                }
                self->deleteLater();
            });
}

void DdeConnectBridge::setLocked(const QString &deviceId, bool locked)
{
    invokeAction(deviceId, QStringLiteral("/lockdevice"),
                 QStringLiteral("org.ddeconnect.device.lockdevice"),
                 QStringLiteral("setLocked"), QVariantList{locked}, {},
                 locked ? tr("锁定设备失败") : tr("解锁设备失败"));
}

void DdeConnectBridge::requestVirtualMonitor(const QString &deviceId)
{
    QDBusMessage message = QDBusMessage::createMethodCall(
            kService, kDevicePathPrefix + deviceId + QStringLiteral("/virtualmonitor"),
            QStringLiteral("org.ddeconnect.device.virtualmonitor"),
            QStringLiteral("requestVirtualMonitor"));
    message.setAutoStartService(false);
    const QDBusPendingCall pending =
            QDBusConnection::sessionBus().asyncCall(message, 15000);
    auto *watcher = new QDBusPendingCallWatcher(pending, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this](QDBusPendingCallWatcher *self) {
                const QDBusPendingReply<bool> reply = *self;
                if (reply.isError() || !reply.value()) {
                    Q_EMIT actionMessage(tr("无法启动外接显示器会话"), false);
                } else {
                    Q_EMIT actionMessage(tr("已请求外接显示器会话"), true);
                }
                self->deleteLater();
            });
}

void DdeConnectBridge::dismissNotification(const QString &deviceId,
                                           const QString &notificationId)
{
    if (notificationId.isEmpty())
        return;
    invokeAction(deviceId,
                 QStringLiteral("/notifications/") + notificationId,
                 QStringLiteral("org.ddeconnect.device.notifications.notification"),
                 QStringLiteral("dismiss"), {}, {}, tr("关闭通知失败"));
}

void DdeConnectBridge::replyNotification(const QString &deviceId,
                                         const QString &notificationId,
                                         const QString &message)
{
    if (notificationId.isEmpty() || message.isEmpty())
        return;
    invokeAction(deviceId,
                 QStringLiteral("/notifications/") + notificationId,
                 QStringLiteral("org.ddeconnect.device.notifications.notification"),
                 QStringLiteral("sendReply"), QVariantList{message},
                 tr("已发送回复"), tr("发送回复失败"));
}

void DdeConnectBridge::setRemoteSinkVolume(const QString &deviceId,
                                           const QString &name, int volume)
{
    invokeAction(deviceId, QStringLiteral("/remotesystemvolume"),
                 QStringLiteral("org.ddeconnect.device.remotesystemvolume"),
                 QStringLiteral("sendVolume"), QVariantList{name, volume}, {},
                 tr("调整设备音量失败"));
}

void DdeConnectBridge::setRemoteSinkMuted(const QString &deviceId,
                                          const QString &name, bool muted)
{
    invokeAction(deviceId, QStringLiteral("/remotesystemvolume"),
                 QStringLiteral("org.ddeconnect.device.remotesystemvolume"),
                 QStringLiteral("sendMuted"), QVariantList{name, muted}, {},
                 tr("切换静音失败"));
}

void DdeConnectBridge::setRemoteMediaVolume(const QString &deviceId, int volume)
{
    setRemoteProperty(deviceId, QStringLiteral("/mprisremote"),
                      QStringLiteral("org.ddeconnect.device.mprisremote"),
                      QStringLiteral("volume"), volume, tr("调整媒体音量失败"));
}

void DdeConnectBridge::setRemoteMediaPosition(const QString &deviceId, int position)
{
    setRemoteProperty(deviceId, QStringLiteral("/mprisremote"),
                      QStringLiteral("org.ddeconnect.device.mprisremote"),
                      QStringLiteral("position"), position, tr("跳转播放位置失败"));
}

void DdeConnectBridge::setRemoteMediaPlayer(const QString &deviceId,
                                            const QString &player)
{
    setRemoteProperty(deviceId, QStringLiteral("/mprisremote"),
                      QStringLiteral("org.ddeconnect.device.mprisremote"),
                      QStringLiteral("player"), player, tr("切换播放器失败"));
}

void DdeConnectBridge::moveRemoteCursor(const QString &deviceId, int dx, int dy)
{
    invokeAction(deviceId, QStringLiteral("/remotecontrol"),
                 QStringLiteral("org.ddeconnect.device.remotecontrol"),
                 QStringLiteral("moveCursor"),
                 QVariantList{QVariant::fromValue(QPoint(dx, dy))}, {}, {}, 1000);
}

void DdeConnectBridge::sendRemoteMouseCommand(const QString &deviceId,
                                              const QVariantMap &command)
{
    if (command.isEmpty())
        return;
    invokeAction(deviceId, QStringLiteral("/remotecontrol"),
                 QStringLiteral("org.ddeconnect.device.remotecontrol"),
                 QStringLiteral("sendCommand"), QVariantList{command}, {}, {}, 1000);
}

void DdeConnectBridge::launchSms(const QString &deviceId)
{
    invokeAction(deviceId, QStringLiteral("/sms"),
                 QStringLiteral("org.ddeconnect.device.sms"),
                 QStringLiteral("launchApp"), {}, tr("已打开短信应用"), tr("打开短信应用失败"));
}

void DdeConnectBridge::runAction(bool isPing, const QString &deviceId,
                                 const QString &deviceName)
{
    const QString path = kDevicePathPrefix + deviceId
            + (isPing ? QStringLiteral("/ping") : QStringLiteral("/findmyphone"));
    const QString interfaceName = isPing
            ? QStringLiteral("org.ddeconnect.device.ping")
            : QStringLiteral("org.ddeconnect.device.findmyphone");
    const QString method = isPing ? QStringLiteral("sendPing") : QStringLiteral("ring");

    QDBusMessage message = QDBusMessage::createMethodCall(kService, path,
                                                         interfaceName, method);
    message.setAutoStartService(false);
    const QDBusPendingCall pending =
            QDBusConnection::sessionBus().asyncCall(message, kActionTimeoutMs);
    auto *watcher = new QDBusPendingCallWatcher(pending, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, isPing, deviceName](QDBusPendingCallWatcher *self) {
                const QString name = deviceName.isEmpty() ? tr("设备") : deviceName;
                if (self->isError()) {
                    qWarning().noquote() << "ddeconnect-bridge: action failed:"
                                         << self->error().message();
                    Q_EMIT actionMessage(
                            isPing ? tr("向 %1 发送 Ping 失败").arg(name)
                                   : tr("请求 %1 响铃失败").arg(name),
                            false);
                } else {
                    Q_EMIT actionMessage(
                            isPing ? tr("已向 %1 发送 Ping").arg(name)
                                   : tr("正在响铃：%1").arg(name),
                            true);
                }
                self->deleteLater();
            });
}

void DdeConnectBridge::setReady(bool ready)
{
    if (m_ready == ready)
        return;
    m_ready = ready;
    Q_EMIT readyChanged();
}

void DdeConnectBridge::setAvailable(bool available)
{
    if (m_available == available)
        return;
    m_available = available;
    Q_EMIT availableChanged();
}

void DdeConnectBridge::setDevices(const QVariantList &devices)
{
    if (m_devices == devices)
        return;
    m_devices = devices;
    Q_EMIT devicesChanged();
}
