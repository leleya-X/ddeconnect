// SPDX-License-Identifier: MIT
#include "ddeconnectbridge.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusError>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDebug>
#include <QMetaType>
#include <QTimer>
#include <QtGlobal>

#include <algorithm>

namespace {

const QString kService = QStringLiteral("org.ddeconnect");
const QString kDaemonPath = QStringLiteral("/modules/ddeconnect");
const QString kDaemonInterface = QStringLiteral("org.ddeconnect.daemon");
const QString kDevicePathPrefix = QStringLiteral("/modules/ddeconnect/devices/");
const QString kDeviceInterface = QStringLiteral("org.ddeconnect.device");
const QString kPropertiesInterface = QStringLiteral("org.freedesktop.DBus.Properties");

constexpr int kPollIntervalMs = 2000;
constexpr int kCallTimeoutMs = 800;
constexpr int kActionTimeoutMs = 3000;

QStringList toStringList(const QVariant &value)
{
    return qdbus_cast<QStringList>(value);
}

} // namespace

DdeConnectBridge::DdeConnectBridge(QObject *parent)
    : QObject(parent)
    , m_timer(new QTimer(this))
{
    m_timer->setInterval(kPollIntervalMs);
    m_timer->setSingleShot(false);
    connect(m_timer, &QTimer::timeout, this, &DdeConnectBridge::poll);
}

void DdeConnectBridge::setActive(bool active)
{
    if (m_active == active)
        return;

    m_active = active;
    emit activeChanged();

    if (m_active) {
        m_timer->start();
        refresh();
    } else {
        m_timer->stop();
        m_reportedUnavailable = false;
        setDevices({});
        setAvailable(false);
        setReady(false);
    }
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
            // started the daemon. Ask D-Bus to activate it; the next poll
            // reads the device list once the service has acquired its name.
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

void DdeConnectBridge::poll()
{
    refresh();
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
                    emit actionMessage(
                            isPing ? tr("向 %1 发送 Ping 失败").arg(name)
                                   : tr("请求 %1 响铃失败").arg(name),
                            false);
                } else {
                    emit actionMessage(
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
    emit readyChanged();
}

void DdeConnectBridge::setAvailable(bool available)
{
    if (m_available == available)
        return;
    m_available = available;
    emit availableChanged();
}

void DdeConnectBridge::setDevices(const QVariantList &devices)
{
    if (m_devices == devices)
        return;
    m_devices = devices;
    emit devicesChanged();
}
