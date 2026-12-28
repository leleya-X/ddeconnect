// SPDX-License-Identifier: MIT
#include "ddeconnectbridge.h"

#include <DIconTheme>

#include <QIcon>
#include <QQuickImageProvider>
#include <QQmlExtensionPlugin>
#include <QQmlEngine>
#include <qqml.h>

namespace {

class DdeConnectIconProvider final : public QQuickImageProvider
{
public:
    DdeConnectIconProvider()
        : QQuickImageProvider(QQuickImageProvider::Pixmap)
    {
    }

    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override
    {
        const QSize target = requestedSize.isValid() && !requestedSize.isEmpty()
                ? requestedSize
                : QSize(64, 64);
        QIcon icon = Dtk::Gui::DIconTheme::findQIcon(id);
        if (icon.isNull())
            icon = QIcon::fromTheme(id);
        if (icon.isNull())
            icon = Dtk::Gui::DIconTheme::findQIcon(QStringLiteral("image-missing"));
        if (icon.isNull()) {
            QPixmap empty(target);
            empty.fill(Qt::transparent);
            if (size)
                *size = empty.size();
            return empty;
        }

        const QPixmap pixmap = icon.pixmap(target);
        if (size)
            *size = pixmap.size();
        return pixmap;
    }
};

} // namespace

class DdeConnectBackendPlugin final : public QQmlExtensionPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QQmlExtensionInterface_iid)

public:
    void initializeEngine(QQmlEngine *engine, const char *uri) override
    {
        Q_UNUSED(uri)
        engine->addImageProvider(QStringLiteral("ddeconnecticon"),
                                 new DdeConnectIconProvider);
    }

    void registerTypes(const char *uri) override
    {
        qmlRegisterType<DdeConnectBridge>(uri, 1, 0, "DdeConnectBridge");
    }
};

#include "plugin.moc"
