// SPDX-License-Identifier: MIT
#pragma once

#include <QDBusMessage>
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class QTimer;

class KdeConnectBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)

public:
    explicit KdeConnectBridge(QObject *parent = nullptr);

    bool active() const { return m_active; }
    void setActive(bool active);
    bool ready() const { return m_ready; }
    bool available() const { return m_available; }
    QVariantList devices() const { return m_devices; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void ping(const QString &deviceId, const QString &deviceName);
    Q_INVOKABLE void ring(const QString &deviceId, const QString &deviceName);

signals:
    void activeChanged();
    void readyChanged();
    void availableChanged();
    void devicesChanged();
    void actionMessage(const QString &message, bool success);

private:
    void poll();
    void runAction(bool isPing, const QString &deviceId, const QString &deviceName);
    QVariantList buildDevices(const QStringList &ids) const;
    QVariantMap readProperties(const QString &path, const QString &interfaceName) const;
    QDBusMessage callBlocking(const QString &path, const QString &interfaceName,
                              const QString &method, const QVariantList &arguments) const;
    void setReady(bool ready);
    void setAvailable(bool available);
    void setDevices(const QVariantList &devices);

    bool m_active = false;
    bool m_ready = false;
    bool m_available = false;
    bool m_reportedUnavailable = false;
    QVariantList m_devices;
    QTimer *m_timer = nullptr;
};
