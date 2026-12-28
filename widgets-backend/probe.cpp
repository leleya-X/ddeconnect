// SPDX-License-Identifier: MIT
#include "ddeconnectbridge.h"

#include <QCoreApplication>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    DdeConnectBridge bridge;

    QObject::connect(&bridge, &DdeConnectBridge::readyChanged, &app,
                     [&bridge]() { qInfo() << "ready" << bridge.ready(); });
    QObject::connect(&bridge, &DdeConnectBridge::availableChanged, &app,
                     [&bridge]() { qInfo() << "available" << bridge.available(); });
    QObject::connect(&bridge, &DdeConnectBridge::devicesChanged, &app,
                     [&bridge]() {
                         QJsonArray array;
                         for (const QVariant &device : bridge.devices())
                             array.append(QJsonObject::fromVariantMap(device.toMap()));
                         qInfo().noquote()
                                 << "devices"
                                 << QJsonDocument(array).toJson(QJsonDocument::Compact);
                     });
    QObject::connect(&bridge, &DdeConnectBridge::actionMessage, &app,
                     [](const QString &message, bool success) {
                         qInfo().noquote() << (success ? "action ok:" : "action error:")
                                           << message;
                     });

    bridge.setActive(true);
    QTimer::singleShot(2500, &app, &QCoreApplication::quit);
    return app.exec();
}
