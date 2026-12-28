/*
 * SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <DMainWindow>
#include <DProgressBar>
#include <DStackedWidget>
#include <DWidget>
#include <DPushButton>
#include <DToolButton>
#include <KPluginMetaData>
#include <QModelIndex>
#include <QStringList>
#include <QVector>

class DaemonDbusInterface;
class DeviceDbusInterface;
class DevicesModel;
class LockDeviceDbusInterface;
class QVBoxLayout;
class ShareDbusInterface;
class QStandardItemModel;

namespace Dtk::Widget {
class DLabel;
class DLineEdit;
class DListView;
}

class SettingsWindow : public Dtk::Widget::DMainWindow
{
    Q_OBJECT

public:
    explicit SettingsWindow(Dtk::Widget::DWidget *parent = nullptr);
    ~SettingsWindow() override;

    void openDevice(const QString &deviceId, const QString &pluginId = QString());

private Q_SLOTS:
    void rebuildDeviceList();
    void deviceSelectionChanged(const QModelIndex &previous);
    void refreshDevices();
    void renameDevice();
    void saveAnnouncedName();
    void updateAnnouncedName(const QString &name);
    void updateLinkProviders(const QStringList &providers);
    void updatePairStateFromSignal(int state);
    void pairingFailed(const QString &error);
    void deviceNameChanged(const QString &name);
    void rebuildPluginList();
    void showPluginConfiguration();
    void showControlPage();

private:
    void buildUi();
    void setDevice(const QString &deviceId);
    void clearDevice();
    void setRenameMode(bool editing);
    void applyPendingSelection();
    QModelIndex findDeviceIndex(const QString &deviceId) const;
    void openPluginConfig(const QString &pluginId);
    void rebuildControlList();
    void invokeControlAction(const QString &action);
    void expandToContents();
    void updatePairControls(int state);
    void setMessage(const QString &message);

    DevicesModel *m_devicesModel = nullptr;
    DaemonDbusInterface *m_daemon = nullptr;
    DeviceDbusInterface *m_currentDevice = nullptr;
    QVector<KPluginMetaData> m_pluginMetadata;

    QString m_currentDeviceId;
    QString m_pendingDeviceId;
    QString m_pendingPluginId;
    QString m_announcedName;
    QString m_pluginConfigFile;

    bool m_updatingDeviceList = false;
    bool m_updatingPlugins = false;
    bool m_updatingLinkProviders = false;
    bool m_daemonAvailable = false;

    Dtk::Widget::DLabel *m_announcedNameLabel = nullptr;
    Dtk::Widget::DLineEdit *m_announcedNameEdit = nullptr;
    Dtk::Widget::DPushButton *m_renameEditButton = nullptr;
    Dtk::Widget::DPushButton *m_renameSaveButton = nullptr;
    Dtk::Widget::DListView *m_deviceList = nullptr;
    QStandardItemModel *m_deviceModel = nullptr;
    Dtk::Widget::DListView *m_linkProvidersList = nullptr;
    QStandardItemModel *m_linkProvidersModel = nullptr;
    Dtk::Widget::DLabel *m_linkProvidersLabel = nullptr;
    Dtk::Widget::DPushButton *m_refreshButton = nullptr;

    Dtk::Widget::DStackedWidget *m_stack = nullptr;
    Dtk::Widget::DLabel *m_deviceNameLabel = nullptr;
    Dtk::Widget::DLabel *m_statusLabel = nullptr;
    Dtk::Widget::DLabel *m_verificationKeyLabel = nullptr;
    Dtk::Widget::DLabel *m_messageLabel = nullptr;
    Dtk::Widget::DLabel *m_pluginsLabel = nullptr;
    Dtk::Widget::DLabel *m_controlHintLabel = nullptr;
    Dtk::Widget::DToolButton *m_pluginConfigButton = nullptr;
    Dtk::Widget::DToolButton *m_backButton = nullptr;
    Dtk::Widget::DProgressBar *m_pairingProgress = nullptr;
    Dtk::Widget::DToolButton *m_pairButton = nullptr;
    Dtk::Widget::DToolButton *m_unpairButton = nullptr;
    Dtk::Widget::DToolButton *m_acceptButton = nullptr;
    Dtk::Widget::DToolButton *m_rejectButton = nullptr;
    Dtk::Widget::DToolButton *m_cancelButton = nullptr;
    Dtk::Widget::DToolButton *m_pingButton = nullptr;
    Dtk::Widget::DListView *m_pluginList = nullptr;
    QStandardItemModel *m_pluginModel = nullptr;
    Dtk::Widget::DListView *m_controlList = nullptr;
    QStandardItemModel *m_controlModel = nullptr;
    LockDeviceDbusInterface *m_lockDevice = nullptr;
    ShareDbusInterface *m_shareDevice = nullptr;
};
