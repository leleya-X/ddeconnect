// SPDX-License-Identifier: MIT
#pragma once

#include <QDBusMessage>
#include <QObject>
#include <QByteArray>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class QDBusServiceWatcher;
class QTimer;

class DdeConnectBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)

public:
    explicit DdeConnectBridge(QObject *parent = nullptr);

    bool active() const { return m_active; }
    void setActive(bool active);
    bool ready() const { return m_ready; }
    bool available() const { return m_available; }
    QVariantList devices() const { return m_devices; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void ping(const QString &deviceId, const QString &deviceName);
    Q_INVOKABLE void ring(const QString &deviceId, const QString &deviceName);
    Q_INVOKABLE void shareFiles(const QString &deviceId, const QStringList &fileUrls);
    Q_INVOKABLE void chooseAndShareFiles(const QString &deviceId);
    Q_INVOKABLE void shareText(const QString &deviceId, const QString &text);
    Q_INVOKABLE void shareUrl(const QString &deviceId, const QString &url);
    Q_INVOKABLE void sendClipboard(const QString &deviceId);
    Q_INVOKABLE void browseFiles(const QString &deviceId);
    Q_INVOKABLE void triggerRemoteCommand(const QString &deviceId, const QString &key);
    Q_INVOKABLE void setLocked(const QString &deviceId, bool locked);
    Q_INVOKABLE void requestVirtualMonitor(const QString &deviceId);
    Q_INVOKABLE void dismissNotification(const QString &deviceId, const QString &notificationId);
    Q_INVOKABLE void replyNotification(const QString &deviceId, const QString &notificationId,
                                       const QString &message);
    Q_INVOKABLE void setRemoteSinkVolume(const QString &deviceId, const QString &name, int volume);
    Q_INVOKABLE void setRemoteSinkMuted(const QString &deviceId, const QString &name, bool muted);
    Q_INVOKABLE void setRemoteMediaVolume(const QString &deviceId, int volume);
    Q_INVOKABLE void setRemoteMediaPosition(const QString &deviceId, int position);
    Q_INVOKABLE void setRemoteMediaPlayer(const QString &deviceId, const QString &player);
    Q_INVOKABLE void moveRemoteCursor(const QString &deviceId, int dx, int dy);
    Q_INVOKABLE void sendRemoteMouseCommand(const QString &deviceId, const QVariantMap &command);
    Q_INVOKABLE void launchSms(const QString &deviceId);
    Q_INVOKABLE void requestRemoteMedia(const QString &deviceId);
    Q_INVOKABLE void remoteMediaAction(const QString &deviceId, const QString &action);
    Q_INVOKABLE void sendRemoteKey(const QString &deviceId, int key, int modifiers, const QString &text);
    Q_INVOKABLE void sendRemoteKeyPress(const QString &deviceId, const QString &key, int specialKey);

Q_SIGNALS:
    void activeChanged();
    void readyChanged();
    void availableChanged();
    void devicesChanged();
    void actionMessage(const QString &message, bool success);

private:
    void installSubscriptions();
    void scheduleRefresh();
    void runAction(bool isPing, const QString &deviceId, const QString &deviceName);
    void invokeAction(const QString &deviceId, const QString &pathSuffix,
                      const QString &interfaceName, const QString &method,
                      const QVariantList &arguments, const QString &successMessage,
                      const QString &failureMessage, int timeoutMs = 3000);
    QVariantList parseRemoteCommands(const QVariant &value) const;
    QVariantList parseNotifications(const QString &path) const;
    QVariantList parseSinks(const QVariant &value) const;
    void setRemoteProperty(const QString &deviceId, const QString &pathSuffix,
                           const QString &interfaceName, const QString &property,
                           const QVariant &value, const QString &failureMessage);
    QString deviceName(const QString &deviceId) const;
    QVariantList buildDevices(const QStringList &ids) const;
    QVariantMap readProperties(const QString &path, const QString &interfaceName) const;
    QDBusMessage callBlocking(const QString &path, const QString &interfaceName,
                              const QString &method, const QVariantList &arguments) const;
    void setReady(bool ready);
    void setAvailable(bool available);
    void setDevices(const QVariantList &devices);

private Q_SLOTS:
    void onAnySignal();
    void onStringSignal(const QString &value);
    void onBoolSignal(bool value);
    void onIntSignal(int value);
    void onStringBoolSignal(const QString &value, bool flag);
    void onStringIntSignal(const QString &value, int number);
    void onBoolIntSignal(bool flag, int number);
    void onByteArraySignal(const QByteArray &value);

private:
    bool m_active = false;
    bool m_ready = false;
    bool m_available = false;
    bool m_reportedUnavailable = false;
    QVariantList m_devices;
    QTimer *m_refreshTimer = nullptr;
    QDBusServiceWatcher *m_serviceWatcher = nullptr;
    bool m_subscribed = false;
};
