/**
 * SPDX-FileCopyrightText: 2022 Nicolas Fella <nicolas.fella@gmx.de>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 */

#include "openconfig.h"

#include <QDebug>
#include <QProcess>
#include <QProcessEnvironment>

void OpenConfig::setXdgActivationToken(const QString &token)
{
    m_currentToken = token;
}

void OpenConfig::openConfiguration(const QString &deviceId, const QString &pluginId)
{
    QStringList args;

    QString argument;

    if (!deviceId.isEmpty()) {
        args << QStringLiteral("--args");
        argument = deviceId;

        if (!pluginId.isEmpty()) {
            argument += QLatin1Char(':') + pluginId;
        }

        args << argument;
    }

    QProcess process;
    process.setProgram(QStringLiteral("ddeconnect-settings"));
    process.setArguments(args);
    if (!m_currentToken.isEmpty()) {
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("XDG_ACTIVATION_TOKEN"), m_currentToken);
        process.setProcessEnvironment(environment);
    }
    if (!process.startDetached())
        qWarning() << "Failed to launch ddeconnect-settings";

    m_currentToken = QString();
}

#include "moc_openconfig.cpp"
