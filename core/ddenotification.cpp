// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "ddenotification.h"

#include <DNotifySender>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QUuid>

#include <utility>

namespace {

constexpr int kActionDedupMs = 150;

QString notificationService()
{
    return QStringLiteral("org.freedesktop.Notifications");
}

QString notificationPath()
{
    return QStringLiteral("/org/freedesktop/Notifications");
}

QString notificationInterface()
{
    return QStringLiteral("org.freedesktop.Notifications");
}

} // namespace

DdeNotificationAction::DdeNotificationAction(const QString &label, QObject *parent)
    : QObject(parent)
    , m_label(label)
{
}

QString DdeNotificationAction::label() const
{
    return m_label;
}

DdeNotification::DdeNotification(const QString &eventId, NotificationFlags flags, QObject *parent)
    : QObject(parent)
    , m_eventId(eventId)
    , m_persistent(flags.testFlag(Persistent))
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.connect(QString(),
                notificationPath(),
                notificationInterface(),
                QStringLiteral("ActionInvoked"),
                this,
                SLOT(onActionInvoked(uint,QString)));
    bus.connect(QString(),
                notificationPath(),
                notificationInterface(),
                QStringLiteral("NotificationClosed"),
                this,
                SLOT(onNotificationClosed(uint,uint)));
    // Some Deepin services also emit the notification signals on the
    // DDE-specific interface. The deduplication in the slots keeps this
    // safe when a service exposes both interfaces.
    bus.connect(QString(),
                notificationPath(),
                QStringLiteral("org.deepin.dde.Notification1"),
                QStringLiteral("ActionInvoked"),
                this,
                SLOT(onActionInvoked(uint,QString)));
    bus.connect(QString(),
                notificationPath(),
                QStringLiteral("org.deepin.dde.Notification1"),
                QStringLiteral("NotificationClosed"),
                this,
                SLOT(onNotificationClosed(uint,uint)));
}

DdeNotification::~DdeNotification()
{
    removePixmapFile();
}

void DdeNotification::setComponentName(const QString &name)
{
    m_componentName = name;
}

void DdeNotification::setTitle(const QString &title)
{
    m_title = title;
}

void DdeNotification::setText(const QString &text)
{
    m_text = text;
}

void DdeNotification::setIconName(const QString &iconName)
{
    m_iconName = iconName;
}

void DdeNotification::setPixmap(const QPixmap &pixmap)
{
    m_pixmap = pixmap;
    if (m_pixmap.isNull()) {
        removePixmapFile();
    } else {
        savePixmapFile();
    }
}

void DdeNotification::setHint(const QString &key, const QVariant &value)
{
    m_hints.insert(key, value);
}

void DdeNotification::clearActions()
{
    for (const ActionEntry &entry : std::as_const(m_actions)) {
        if (entry.action) {
            entry.action->deleteLater();
        }
    }
    m_actions.clear();
}

DdeNotificationAction *DdeNotification::addAction(const QString &label)
{
    auto *action = new DdeNotificationAction(label, this);
    ActionEntry entry;
    entry.key = QStringLiteral("ddeconnect-action-%1").arg(m_nextActionId++);
    entry.label = label;
    entry.action = action;
    m_actions.append(entry);
    return action;
}

DdeNotificationAction *DdeNotification::addDefaultAction(const QString &label)
{
    for (auto it = m_actions.begin(); it != m_actions.end();) {
        if (it->key == QLatin1String("default")) {
            if (it->action) {
                it->action->deleteLater();
            }
            it = m_actions.erase(it);
        } else {
            ++it;
        }
    }

    auto *action = new DdeNotificationAction(label, this);
    ActionEntry entry;
    entry.key = QStringLiteral("default");
    entry.label = label;
    entry.action = action;
    m_actions.append(entry);
    return action;
}

QString DdeNotification::iconSource() const
{
    if (!m_iconFilePath.isEmpty()) {
        return m_iconFilePath;
    }
    return m_iconName;
}

void DdeNotification::savePixmapFile()
{
    removePixmapFile();

    const QString username = qEnvironmentVariable("USER");
    const QDir dir(QDir::temp().absoluteFilePath(QStringLiteral("ddeconnect_notifications_") + username));
    if (!dir.mkpath(QStringLiteral("."))) {
        qWarning() << "Cannot create notification icon directory" << dir.absolutePath();
        return;
    }
    QFile::setPermissions(dir.absolutePath(),
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

    const QString path = dir.absoluteFilePath(QUuid::createUuid().toString(QUuid::WithoutBraces) + QStringLiteral(".png"));
    if (!m_pixmap.save(path, "PNG")) {
        qWarning() << "Cannot save notification icon to" << path;
        return;
    }
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    m_iconFilePath = path;
    m_ownIconFile = true;
}

void DdeNotification::removePixmapFile()
{
    if (m_ownIconFile && !m_iconFilePath.isEmpty()) {
        QFile::remove(m_iconFilePath);
    }
    m_iconFilePath.clear();
    m_ownIconFile = false;
}

void DdeNotification::sendEvent()
{
    if (m_closed) {
        return;
    }

    QStringList actions;
    for (const ActionEntry &entry : std::as_const(m_actions)) {
        actions << entry.key << entry.label;
    }

    const QString icon = iconSource();
    const int timeout = (m_persistent || m_hints.value(QStringLiteral("resident")).toBool()) ? 0 : -1;

    Dtk::Core::DUtil::DNotifySender sender(m_title);
    sender.appName(m_componentName)
            .appIcon(icon)
            .appBody(m_text)
            .replaceId(m_notificationId)
            .timeOut(timeout)
            .actions(actions)
            .hints(m_hints);
    const QDBusPendingCall call = sender.call();
    m_sendPending = true;

    auto *watcher = new QDBusPendingCallWatcher(call, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *finished) {
        const QDBusPendingReply<uint> reply = *finished;
        if (reply.isError()) {
            qWarning() << "Could not show notification:" << reply.error().name() << reply.error().message();
            m_sendPending = false;
        } else {
            m_notificationId = reply.value();
            m_sendPending = false;
            if (m_closeRequested) {
                sendCloseNotification();
            }
        }
        finished->deleteLater();
    });
}

void DdeNotification::close()
{
    m_closeRequested = true;
    if (m_notificationId != 0) {
        sendCloseNotification();
    } else if (!m_sendPending) {
        deleteLater();
    }
}

void DdeNotification::sendCloseNotification()
{
    if (m_notificationId == 0) {
        return;
    }
    QDBusMessage message = QDBusMessage::createMethodCall(notificationService(),
                                                          notificationPath(),
                                                          notificationInterface(),
                                                          QStringLiteral("CloseNotification"));
    message << m_notificationId;
    QDBusConnection::sessionBus().send(message);
}

void DdeNotification::onActionInvoked(uint id, const QString &actionKey)
{
    if (id == 0 || id != m_notificationId || m_closed) {
        return;
    }

    static thread_local uint lastId = 0;
    static thread_local QString lastKey;
    static thread_local QElapsedTimer lastTime;
    if (lastId == id && lastKey == actionKey && lastTime.isValid() && lastTime.elapsed() < kActionDedupMs) {
        return;
    }
    lastId = id;
    lastKey = actionKey;
    lastTime.restart();

    for (const ActionEntry &entry : std::as_const(m_actions)) {
        if (entry.key == actionKey && entry.action) {
            Q_EMIT entry.action->activated();
        }
    }
}

void DdeNotification::onNotificationClosed(uint id, uint reason)
{
    Q_UNUSED(reason)
    if (id == 0 || id != m_notificationId || m_closed) {
        return;
    }
    m_closed = true;
    Q_EMIT closed();
    deleteLater();
}

void DdeNotification::event(EventType type, const QString &title, const QString &text, QObject *parent)
{
    Q_UNUSED(type)
    auto *notification = new DdeNotification(QStringLiteral("error"), CloseOnTimeout, parent);
    notification->setComponentName(QStringLiteral("org.ddeconnect.daemon"));
    notification->setIconName(QStringLiteral("dialog-error"));
    notification->setTitle(title);
    notification->setText(text);
    notification->sendEvent();
}
