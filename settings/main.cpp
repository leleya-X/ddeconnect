/*
 * SPDX-FileCopyrightText: 2018 Nicolas Fella <nicolas.fella@gmx.de>
 * SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "settingswindow.h"

#include <DApplication>
#include <DGuiApplicationHelper>
#include <DIconTheme>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusInterface>
#include <QDebug>
#include <QIcon>

#include <unistd.h>

#include "kdeconnect-version.h"

DWIDGET_USE_NAMESPACE
DGUI_USE_NAMESPACE

namespace
{
struct LaunchRequest {
    QString deviceId;
    QString pluginId;
};

QCommandLineOption argsOption()
{
    return QCommandLineOption(QStringLiteral("args"), QStringLiteral("Arguments for the configuration module"), QStringLiteral("args"));
}

LaunchRequest parseRequestSpec(const QString &input)
{
    if (input.isEmpty())
        return {};

    LaunchRequest request;
    const qsizetype colon = input.indexOf(QLatin1Char(':'));
    request.deviceId = input.left(colon);
    if (colon >= 0)
        request.pluginId = input.mid(colon + 1);
    return request;
}

}

class SettingsService : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ddeconnect.Settings")

public:
    explicit SettingsService(SettingsWindow *window)
        : QObject(window)
        , m_window(window)
    {
    }

public Q_SLOTS:
    void showDevice(const QString &spec)
    {
        const LaunchRequest request = parseRequestSpec(spec);
        if (!request.deviceId.isEmpty())
            m_window->openDevice(request.deviceId, request.pluginId);
        m_window->showNormal();
        m_window->raise();
        m_window->activateWindow();
    }

private:
    SettingsWindow *m_window = nullptr;
};

int main(int argc, char **argv)
{
    DGuiApplicationHelper::setAttribute(DGuiApplicationHelper::UseInactiveColorGroup, false);
    DGuiApplicationHelper::setAttribute(DGuiApplicationHelper::ColorCompositing, true);

    DApplication *app = DApplication::globalApplication(argc, argv);
    app->setOrganizationName(QStringLiteral("deepin"));
    app->setOrganizationDomain(QStringLiteral("ddeconnect.deepin.org"));
    app->setApplicationName(QStringLiteral("ddeconnect-settings"));
    app->setApplicationDisplayName(QStringLiteral("ddeconnect 设置"));
    app->setApplicationVersion(QStringLiteral(KDECONNECT_VERSION_STRING));
    QIcon applicationIcon = Dtk::Gui::DIconTheme::findQIcon(QStringLiteral("kdeconnect"));
    if (applicationIcon.isNull())
        applicationIcon = QIcon::fromTheme(QStringLiteral("kdeconnect"));
    app->setWindowIcon(applicationIcon);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("ddeconnect 设置"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption(argsOption());
    parser.process(*app);

    const QString launchSpec = parser.value(argsOption());
    const LaunchRequest startupRequest = parseRequestSpec(launchSpec);

    if (!DGuiApplicationHelper::setSingleInstance(QStringLiteral("ddeconnect-settings_%1").arg(getuid()))) {
        QDBusInterface iface(QStringLiteral("org.ddeconnect.Settings"),
                             QStringLiteral("/Settings"),
                             QStringLiteral("org.ddeconnect.Settings"),
                             QDBusConnection::sessionBus());
        if (iface.isValid())
            iface.call(QStringLiteral("showDevice"), launchSpec);
        return 0;
    }

    SettingsWindow window;
    if (!startupRequest.deviceId.isEmpty())
        window.openDevice(startupRequest.deviceId, startupRequest.pluginId);
    window.show();

    SettingsService service(&window);
    QDBusConnection connection = QDBusConnection::sessionBus();
    if (!connection.registerService(QStringLiteral("org.ddeconnect.Settings"))) {
        qWarning() << "Failed to register ddeconnect settings D-Bus service:" << connection.lastError().message();
    } else if (!connection.registerObject(QStringLiteral("/Settings"), &service, QDBusConnection::ExportAllSlots)) {
        qWarning() << "Failed to register ddeconnect settings D-Bus object:" << connection.lastError().message();
    }

    return app->exec();
}

#include "main.moc"
