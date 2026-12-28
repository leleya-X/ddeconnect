// SPDX-License-Identifier: MIT
#include "ddeconnectbridge.h"

#include <QQmlExtensionPlugin>
#include <qqml.h>

class DdeConnectBackendPlugin final : public QQmlExtensionPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)

public:
    void registerTypes(const char *uri) override
    {
        qmlRegisterType<DdeConnectBridge>(uri, 1, 0, "DdeConnectBridge");
    }
};

#include "plugin.moc"
