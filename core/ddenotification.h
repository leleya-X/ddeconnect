// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QFlags>
#include <QObject>
#include <QPixmap>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QList>

#include "ddeconnectcore_export.h"

class KDECONNECTCORE_EXPORT DdeNotificationAction : public QObject
{
    Q_OBJECT

public:
    explicit DdeNotificationAction(const QString &label, QObject *parent = nullptr);

    QString label() const;

Q_SIGNALS:
    void activated();

private:
    QString m_label;
};

class KDECONNECTCORE_EXPORT DdeNotification : public QObject
{
    Q_OBJECT

public:
    enum NotificationFlag {
        CloseOnTimeout = 0x01,
        Persistent = 0x02,
        DefaultEvent = 0x04,
    };
    Q_DECLARE_FLAGS(NotificationFlags, NotificationFlag)

    enum EventType {
        Error,
    };

    explicit DdeNotification(const QString &eventId, NotificationFlags flags = CloseOnTimeout, QObject *parent = nullptr);
    ~DdeNotification() override;

    void setComponentName(const QString &name);
    void setTitle(const QString &title);
    void setText(const QString &text);
    void setIconName(const QString &iconName);
    void setPixmap(const QPixmap &pixmap);
    void setHint(const QString &key, const QVariant &value);
    void clearActions();
    DdeNotificationAction *addAction(const QString &label);
    DdeNotificationAction *addDefaultAction(const QString &label);

    void sendEvent();
    void close();

    static void event(EventType type, const QString &title, const QString &text, QObject *parent = nullptr);

Q_SIGNALS:
    void activated();
    void closed();

private Q_SLOTS:
    void onActionInvoked(uint id, const QString &actionKey);
    void onNotificationClosed(uint id, uint reason);

private:
    struct ActionEntry {
        QString key;
        QString label;
        QPointer<DdeNotificationAction> action;
    };

    QString iconSource() const;
    void savePixmapFile();
    void removePixmapFile();
    void sendCloseNotification();

    QString m_eventId;
    QString m_componentName = QStringLiteral("org.ddeconnect.daemon");
    QString m_title;
    QString m_text;
    QString m_iconName;
    QString m_iconFilePath;
    QVariantMap m_hints;
    QList<ActionEntry> m_actions;
    uint m_notificationId = 0;
    uint m_nextActionId = 1;
    bool m_persistent = false;
    bool m_sendPending = false;
    bool m_closeRequested = false;
    bool m_closed = false;
    bool m_ownIconFile = false;
    QPixmap m_pixmap;
};

Q_DECLARE_OPERATORS_FOR_FLAGS(DdeNotification::NotificationFlags)
