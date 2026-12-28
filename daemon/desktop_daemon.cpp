/**
 * SPDX-FileCopyrightText: 2024 Albert Vaca <albertvaka@gmail.com>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 */

#include "desktop_daemon.h"

#include <QApplication>
#include <QIcon>
#include <QStandardPaths>
#include <QTimer>

#include <KDBusService>
#include <KIO/Global>
#include <KIO/JobTracker>
#include <KLocalizedString>

#include "core/backends/pairinghandler.h"
#include "core/ddenotification.h"
#include "core/device.h"
#include "core/openconfig.h"

DesktopDaemon::DesktopDaemon(QObject *parent)
    : Daemon(parent)
{
    qApp->setWindowIcon(QIcon(QStringLiteral(":/icons/kdeconnect/kdeconnect.png")));
}

void DesktopDaemon::askPairingConfirmation(Device *device)
{
    DdeNotification *notification = new DdeNotification(QStringLiteral("pairingRequest"), DdeNotification::Persistent);
    QTimer::singleShot(PairingHandler::pairingTimeoutMsec, notification, &DdeNotification::close);
    notification->setIconName(QStringLiteral("dialog-information"));
    notification->setComponentName(QStringLiteral("org.ddeconnect.daemon"));
    notification->setTitle(QStringLiteral("ddeconnect"));
    notification->setText(i18n("Pairing request from %1\nKey: %2", device->name().toHtmlEscaped(), device->verificationKey()));
    QString deviceId = device->id();
    auto openSettings = [deviceId] {
        OpenConfig oc;
        oc.openConfiguration(deviceId);
    };

    DdeNotificationAction *openSettingsAction = notification->addDefaultAction(i18n("Open"));
    connect(openSettingsAction, &DdeNotificationAction::activated, openSettings);

    DdeNotificationAction *acceptAction = notification->addAction(i18n("Accept"));
    connect(acceptAction, &DdeNotificationAction::activated, device, &Device::acceptPairing);

    DdeNotificationAction *rejectAction = notification->addAction(i18n("Reject"));
    connect(rejectAction, &DdeNotificationAction::activated, device, &Device::cancelPairing);

    notification->sendEvent();
}

void DesktopDaemon::reportError(const QString &title, const QString &description)
{
    qWarning() << title << ":" << description;
    DdeNotification::event(DdeNotification::Error, title, description);
}

KJobTrackerInterface *DesktopDaemon::jobTracker()
{
    return KIO::getJobTracker();
}

Q_SCRIPTABLE void DesktopDaemon::sendSimpleNotification(const QString &eventId, const QString &title, const QString &text, const QString &iconName)
{
    DdeNotification *notification = new DdeNotification(eventId);
    notification->setIconName(iconName);
    notification->setComponentName(QStringLiteral("org.ddeconnect.daemon"));
    notification->setTitle(title);
    notification->setText(text);
    notification->sendEvent();
}

void DesktopDaemon::quit()
{
    QApplication::quit();
}
