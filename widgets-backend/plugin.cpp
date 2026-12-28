// SPDX-License-Identifier: MIT
#include "kdeconnectbridge.h"

#include <QQmlExtensionPlugin>
#include <qqml.h>

class KdeConnectBackendPlugin final : public QQmlExtensionPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)

public:
    void registerTypes(const char *uri) override
    {
        qmlRegisterType<KdeConnectBridge>(uri, 1, 0, "KdeConnectBridge");
    }
};

#include "plugin.moc"
