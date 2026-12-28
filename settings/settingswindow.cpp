/*
 * SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "settingswindow.h"

#include "core/kdeconnectconfig.h"
#include "core/pairstate.h"
#include "interfaces/dbusinterfaces.h"
#include "interfaces/dbushelpers.h"
#include "interfaces/devicesmodel.h"
#include "pluginconfigdialogs.h"
#include "plugincontrolsdialogs.h"

#include <DDialog>
#include <DFontSizeManager>
#include <DFrame>
#include <DIconTheme>
#include <DLabel>
#include <DLineEdit>
#include <DListView>
#include <DPalette>
#include <DPushButton>
#include <DStandardItem>
#include <DStyledItemDelegate>
#include <DTitlebar>

#include <QAction>
#include <QCollator>
#include <QDBusPendingReply>
#include <QFileDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QIcon>
#include <QSettings>
#include <QStandardItemModel>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

DWIDGET_USE_NAMESPACE
DGUI_USE_NAMESPACE

namespace
{
QString displayNameForLinkProvider(const QString &providerId)
{
    if (providerId == QLatin1String("BluetoothLinkProvider"))
        return QStringLiteral("蓝牙");
    if (providerId == QLatin1String("LoopbackLinkProvider"))
        return QStringLiteral("回环");
    if (providerId == QLatin1String("LanLinkProvider"))
        return QStringLiteral("网络");
    return providerId;
}

QString groupLabelForStatus(int status)
{
    switch (status) {
    case int(DevicesModel::Reachable | DevicesModel::Paired):
        return QStringLiteral("已连接");
    case int(DevicesModel::Reachable):
        return QStringLiteral("可用设备");
    case int(DevicesModel::Paired):
        return QStringLiteral("已记住");
    default:
        return QStringLiteral("其他设备");
    }
}

DToolButton *makeToolButton(const QString &text, const QString &iconName, QWidget *parent)
{
    auto *button = new DToolButton(parent);
    button->setText(text);
    button->setIcon(DIconTheme::findQIcon(iconName));
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setAutoRaise(true);
    return button;
}

void showWarningDialog(QWidget *parent, const QString &title, const QString &message)
{
    DDialog dialog(parent);
    dialog.setIcon(QIcon::fromTheme(QStringLiteral("dialog-warning")));
    dialog.setTitle(title);
    dialog.setMessage(message);
    dialog.setWordWrapMessage(true);
    dialog.setOnButtonClickedClose(true);
    dialog.addButton(QStringLiteral("确定"), true, DDialog::ButtonRecommend);
    dialog.exec();
}

}

SettingsWindow::SettingsWindow(DWidget *parent)
    : Dtk::Widget::DMainWindow(parent)
{
    setWindowTitle(QStringLiteral("ddeconnect 设置"));
    QIcon windowIcon = Dtk::Gui::DIconTheme::findQIcon(QStringLiteral("kdeconnect"));
    if (windowIcon.isNull())
        windowIcon = QIcon::fromTheme(QStringLiteral("kdeconnect"));
    setWindowIcon(windowIcon);
    if (DTitlebar *bar = titlebar()) {
        bar->setTitle(QStringLiteral("ddeconnect 设置"));
        bar->setIcon(windowIcon);
    }
    m_pluginMetadata = KPluginMetaData::findPlugins(QStringLiteral("ddeconnect"));

    m_daemon = new DaemonDbusInterface(this);
    m_devicesModel = new DevicesModel(this);

    buildUi();

    connect(m_devicesModel, &QAbstractItemModel::modelReset, this, &SettingsWindow::rebuildDeviceList);
    connect(m_devicesModel, &QAbstractItemModel::rowsInserted, this, &SettingsWindow::rebuildDeviceList);
    connect(m_devicesModel, &QAbstractItemModel::rowsRemoved, this, &SettingsWindow::rebuildDeviceList);
    connect(m_devicesModel, &QAbstractItemModel::dataChanged, this, &SettingsWindow::rebuildDeviceList);
    connect(m_devicesModel, &QAbstractItemModel::layoutChanged, this, &SettingsWindow::rebuildDeviceList);

    connect(m_daemon, &DaemonDbusInterface::announcedNameChanged, this, &SettingsWindow::updateAnnouncedName);
    connect(m_daemon, &DaemonDbusInterface::linkProvidersChanged, this, &SettingsWindow::updateLinkProviders);

    setWhenAvailable(
        m_daemon->announcedName(),
        [this](bool error, const QString &name) {
            if (error) {
                m_announcedNameLabel->setText(QStringLiteral("错误：ddeconnect 未运行"));
                m_renameEditButton->setEnabled(false);
                return;
            }
            m_daemonAvailable = true;
            updateAnnouncedName(name);
        },
        this);

    setWhenAvailable(
        m_daemon->linkProviders(),
        [this](bool error, const QStringList &providers) {
            if (!error)
                updateLinkProviders(providers);
        },
        this);

    rebuildDeviceList();
}

SettingsWindow::~SettingsWindow() = default;

void SettingsWindow::buildUi()
{
    auto *sidebar = new DWidget(this);
    auto *sidebarLayout = new QVBoxLayout(sidebar);

    auto *localNameTitle = new DLabel(QStringLiteral("本机名称"), sidebar);
    localNameTitle->setTextFormat(Qt::PlainText);
    sidebarLayout->addWidget(localNameTitle);

    auto *nameRow = new QHBoxLayout;

    m_announcedNameLabel = new DLabel(sidebar);
    m_announcedNameLabel->setTextFormat(Qt::PlainText);
    m_announcedNameLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_announcedNameLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_announcedNameLabel->setText(QStringLiteral("读取中…"));
    nameRow->addWidget(m_announcedNameLabel, 1);

    m_announcedNameEdit = new DLineEdit(sidebar);
    m_announcedNameEdit->setPlaceholderText(QStringLiteral("设备名称"));
    m_announcedNameEdit->setClearButtonEnabled(true);
    m_announcedNameEdit->hide();
    nameRow->addWidget(m_announcedNameEdit, 1);

    m_renameEditButton = new DPushButton(QStringLiteral("修改"), sidebar);
    m_renameEditButton->setEnabled(false);
    nameRow->addWidget(m_renameEditButton);

    m_renameSaveButton = new DPushButton(QStringLiteral("保存"), sidebar);
    m_renameSaveButton->hide();
    nameRow->addWidget(m_renameSaveButton);

    sidebarLayout->addLayout(nameRow);

    auto *line = new DHorizontalLine(sidebar);
    sidebarLayout->addWidget(line);

    m_deviceModel = new QStandardItemModel(this);
    m_deviceList = new DListView(sidebar);
    m_deviceList->setModel(m_deviceModel);
    m_deviceList->setSelectionMode(DListView::SingleSelection);
    m_deviceList->setEditTriggers(DListView::NoEditTriggers);
    m_deviceList->setFrameShape(DFrame::NoFrame);
    m_deviceList->setFocusPolicy(Qt::StrongFocus);
    m_deviceList->setItemSpacing(0);
    sidebarLayout->addWidget(m_deviceList, 1);

    m_linkProvidersLabel = new DLabel(QStringLiteral("连接方式"), sidebar);
    m_linkProvidersLabel->setTextFormat(Qt::PlainText);
    m_linkProvidersLabel->hide();
    sidebarLayout->addWidget(m_linkProvidersLabel);

    m_linkProvidersModel = new QStandardItemModel(this);
    m_linkProvidersList = new DListView(sidebar);
    m_linkProvidersList->setModel(m_linkProvidersModel);
    m_linkProvidersList->setEditTriggers(DListView::NoEditTriggers);
    m_linkProvidersList->setSelectionMode(DListView::SingleSelection);
    m_linkProvidersList->setFrameShape(DFrame::NoFrame);
    m_linkProvidersList->setItemSpacing(0);
    m_linkProvidersList->hide();
    sidebarLayout->addWidget(m_linkProvidersList);

    m_refreshButton = new DPushButton(QStringLiteral("刷新设备"), sidebar);
    sidebarLayout->addWidget(m_refreshButton);

    setSidebarWidget(sidebar);
    setSidebarWidth(sidebar->sizeHint().width());
    setSidebarVisible(true);

    m_stack = new DStackedWidget(this);
    m_stack->setBackgroundRole(DPalette::Window);
    m_stack->setAutoFillBackground(true);

    auto *noDevicePage = new DWidget(m_stack);
    noDevicePage->setBackgroundRole(DPalette::Window);
    noDevicePage->setAutoFillBackground(true);
    auto *noDeviceLayout = new QVBoxLayout(noDevicePage);
    noDeviceLayout->addStretch();

    auto *noDeviceLabel = new DLabel(noDevicePage);
    noDeviceLabel->setTextFormat(Qt::RichText);
    noDeviceLabel->setAlignment(Qt::AlignCenter);
    noDeviceLabel->setWordWrap(true);
    noDeviceLabel->setText(QStringLiteral(
        "<h3>未选择设备</h3>"
        "<p>请从左侧选择设备。</p>"
        "<p>如果设备没有出现，请确认另一台设备已安装兼容的 KDE Connect/ddeconnect 应用，并且与本机处于同一网络。</p>"));
    noDeviceLayout->addWidget(noDeviceLabel);
    noDeviceLayout->addStretch();
    m_stack->addWidget(noDevicePage);

    auto *controlPage = new DWidget(m_stack);
    controlPage->setBackgroundRole(DPalette::Window);
    controlPage->setAutoFillBackground(true);
    auto *controlLayout = new QVBoxLayout(controlPage);

    auto *deviceHeader = new QHBoxLayout;
    m_pluginConfigButton = makeToolButton(QStringLiteral("配置插件"),
                                          QStringLiteral("settings-configure"),
                                          controlPage);
    m_pluginConfigButton->setToolTip(QStringLiteral("打开此设备的插件配置"));
    deviceHeader->addWidget(m_pluginConfigButton);
    deviceHeader->addSpacing(12);

    m_deviceNameLabel = new DLabel(controlPage);
    m_deviceNameLabel->setTextFormat(Qt::PlainText);
    m_deviceNameLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    DFontSizeManager::instance()->bind(m_deviceNameLabel, DFontSizeManager::T4, QFont::Bold);
    deviceHeader->addWidget(m_deviceNameLabel);

    m_statusLabel = new DLabel(controlPage);
    m_statusLabel->setTextFormat(Qt::PlainText);
    deviceHeader->addWidget(m_statusLabel);
    deviceHeader->addStretch();

    m_pairButton = makeToolButton(QStringLiteral("配对"), QStringLiteral("network-connect"), controlPage);
    m_acceptButton = makeToolButton(QStringLiteral("接受"), QStringLiteral("dialog-ok"), controlPage);
    m_rejectButton = makeToolButton(QStringLiteral("拒绝"), QStringLiteral("dialog-cancel"), controlPage);
    m_cancelButton = makeToolButton(QStringLiteral("取消"), QStringLiteral("dialog-cancel"), controlPage);
    m_pingButton = makeToolButton(QStringLiteral("Ping"), QStringLiteral("hands-free"), controlPage);
    m_unpairButton = makeToolButton(QStringLiteral("解除配对"), QStringLiteral("network-disconnect"), controlPage);
    deviceHeader->addWidget(m_pairButton);
    deviceHeader->addWidget(m_acceptButton);
    deviceHeader->addWidget(m_rejectButton);
    deviceHeader->addWidget(m_cancelButton);
    deviceHeader->addWidget(m_pingButton);
    deviceHeader->addWidget(m_unpairButton);
    controlLayout->addLayout(deviceHeader);

    m_verificationKeyLabel = new DLabel(controlPage);
    m_verificationKeyLabel->setTextFormat(Qt::PlainText);
    m_verificationKeyLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_verificationKeyLabel->hide();
    controlLayout->addWidget(m_verificationKeyLabel);

    m_pairingProgress = new DProgressBar(controlPage);
    m_pairingProgress->setRange(0, 0);
    m_pairingProgress->setTextVisible(false);
    m_pairingProgress->hide();
    controlLayout->addWidget(m_pairingProgress);

    m_messageLabel = new DLabel(controlPage);
    m_messageLabel->setTextFormat(Qt::PlainText);
    m_messageLabel->setWordWrap(true);
    m_messageLabel->setForegroundRole(DPalette::TextWarning);
    m_messageLabel->hide();
    controlLayout->addWidget(m_messageLabel);

    auto *controlsLabel = new DLabel(QStringLiteral("远程控制"), controlPage);
    controlsLabel->setTextFormat(Qt::PlainText);
    controlLayout->addWidget(controlsLabel);

    m_controlHintLabel = new DLabel(controlPage);
    m_controlHintLabel->setTextFormat(Qt::PlainText);
    m_controlHintLabel->setWordWrap(true);
    m_controlHintLabel->setForegroundRole(DPalette::TextTips);
    m_controlHintLabel->hide();
    controlLayout->addWidget(m_controlHintLabel);

    m_controlModel = new QStandardItemModel(this);
    m_controlList = new DListView(controlPage);
    m_controlList->setModel(m_controlModel);
    m_controlList->setSelectionMode(DListView::NoSelection);
    m_controlList->setEditTriggers(DListView::NoEditTriggers);
    m_controlList->setFrameShape(DFrame::NoFrame);
    m_controlList->setItemSpacing(1);
    controlLayout->addWidget(m_controlList, 1);

    m_stack->addWidget(controlPage);

    auto *configPage = new DWidget(m_stack);
    configPage->setBackgroundRole(DPalette::Window);
    configPage->setAutoFillBackground(true);
    auto *configLayout = new QVBoxLayout(configPage);

    auto *configHeader = new QHBoxLayout;
    m_backButton = makeToolButton(QStringLiteral("返回"), QStringLiteral("go-previous"), configPage);
    configHeader->addWidget(m_backButton);
    configHeader->addSpacing(8);
    auto *configTitle = new DLabel(QStringLiteral("插件配置"), configPage);
    configTitle->setTextFormat(Qt::PlainText);
    DFontSizeManager::instance()->bind(configTitle, DFontSizeManager::T4, QFont::Bold);
    configHeader->addWidget(configTitle);
    configHeader->addStretch();
    configLayout->addLayout(configHeader);

    m_pluginsLabel = new DLabel(QStringLiteral("可用插件"), configPage);
    m_pluginsLabel->setTextFormat(Qt::PlainText);
    configLayout->addWidget(m_pluginsLabel);

    m_pluginModel = new QStandardItemModel(this);
    m_pluginList = new DListView(configPage);
    m_pluginList->setModel(m_pluginModel);
    m_pluginList->setSelectionMode(DListView::SingleSelection);
    m_pluginList->setEditTriggers(DListView::NoEditTriggers);
    m_pluginList->setFrameShape(DFrame::NoFrame);
    m_pluginList->setItemSpacing(1);
    configLayout->addWidget(m_pluginList, 1);

    m_stack->addWidget(configPage);
    setCentralWidget(m_stack);
    for (DListView *list : {m_deviceList, m_linkProvidersList, m_pluginList, m_controlList})
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    controlLayout->setSizeConstraint(QLayout::SetMinimumSize);
    configLayout->setSizeConstraint(QLayout::SetMinimumSize);
    noDeviceLayout->setSizeConstraint(QLayout::SetMinimumSize);
    expandToContents();

    connect(m_announcedNameEdit, &DLineEdit::returnPressed, this, &SettingsWindow::saveAnnouncedName);
    connect(m_renameEditButton, &DPushButton::clicked, this, &SettingsWindow::renameDevice);
    connect(m_renameSaveButton, &DPushButton::clicked, this, &SettingsWindow::saveAnnouncedName);
    connect(m_refreshButton, &DPushButton::clicked, this, &SettingsWindow::refreshDevices);
    connect(m_deviceList, QOverload<const QModelIndex &>::of(&DListView::currentChanged), this, &SettingsWindow::deviceSelectionChanged);
    connect(m_pluginConfigButton, &DToolButton::clicked, this, &SettingsWindow::showPluginConfiguration);
    connect(m_backButton, &DToolButton::clicked, this, &SettingsWindow::showControlPage);
    connect(m_controlList, &DListView::clicked, this, [this](const QModelIndex &index) {
        if (index.isValid())
            invokeControlAction(index.data(Qt::UserRole).toString());
    });

    connect(m_pluginModel, &QStandardItemModel::itemChanged, this, [this](QStandardItem *item) {
        if (m_updatingPlugins || !m_currentDevice || !item || !item->isCheckable())
            return;
        const QString pluginId = item->data(Qt::UserRole).toString();
        if (pluginId.isEmpty())
            return;
        m_currentDevice->setPluginEnabled(pluginId, item->checkState() == Qt::Checked);
    });

    connect(m_linkProvidersModel, &QStandardItemModel::itemChanged, this, [this](QStandardItem *item) {
        if (m_updatingLinkProviders || !item || !item->isCheckable())
            return;
        const QString providerId = item->data(Qt::UserRole).toString();
        if (providerId.isEmpty())
            return;
        m_daemon->setLinkProviderState(providerId, item->checkState() == Qt::Checked);
    });

    connect(m_pairButton, &DToolButton::clicked, this, [this]() {
        if (!m_currentDevice)
            return;
        m_messageLabel->hide();
        m_currentDevice->requestPairing();
    });
    connect(m_unpairButton, &DToolButton::clicked, this, [this]() {
        if (m_currentDevice)
            m_currentDevice->unpair();
    });
    connect(m_acceptButton, &DToolButton::clicked, this, [this]() {
        if (m_currentDevice)
            m_currentDevice->acceptPairing();
    });
    connect(m_rejectButton, &DToolButton::clicked, this, [this]() {
        if (m_currentDevice)
            m_currentDevice->cancelPairing();
    });
    connect(m_cancelButton, &DToolButton::clicked, this, [this]() {
        if (m_currentDevice)
            m_currentDevice->cancelPairing();
    });
    connect(m_pingButton, &DToolButton::clicked, this, [this]() {
        if (m_currentDevice)
            m_currentDevice->pluginCall(QStringLiteral("ping"), QStringLiteral("sendPing"));
    });

    m_pairButton->hide();
    m_unpairButton->hide();
    m_acceptButton->hide();
    m_rejectButton->hide();
    m_cancelButton->hide();
    m_pingButton->hide();

    m_stack->setCurrentIndex(0);
    setRenameMode(false);
}

void SettingsWindow::openDevice(const QString &deviceId, const QString &pluginId)
{
    if (deviceId.isEmpty())
        return;

    m_pendingDeviceId = deviceId;
    m_pendingPluginId = pluginId;
    applyPendingSelection();
}

QModelIndex SettingsWindow::findDeviceIndex(const QString &deviceId) const
{
    if (!m_deviceModel || deviceId.isEmpty())
        return {};
    for (int row = 0; row < m_deviceModel->rowCount(); ++row) {
        QStandardItem *item = m_deviceModel->item(row);
        if (item && item->data(Qt::UserRole).toString() == deviceId)
            return item->index();
    }
    return {};
}

void SettingsWindow::applyPendingSelection()
{
    if (m_pendingDeviceId.isEmpty())
        return;

    const QModelIndex index = findDeviceIndex(m_pendingDeviceId);
    if (!index.isValid())
        return;

    const QString deviceId = m_pendingDeviceId;
    const QString pluginId = m_pendingPluginId;
    m_pendingDeviceId.clear();
    m_pendingPluginId.clear();

    m_updatingDeviceList = true;
    m_deviceList->setCurrentIndex(index);
    m_deviceList->scrollTo(index);
    m_updatingDeviceList = false;

    setDevice(deviceId);
    if (!pluginId.isEmpty())
        openPluginConfig(pluginId);
}

void SettingsWindow::rebuildDeviceList()
{
    struct Entry {
        QString id;
        QString name;
        QString statusTip;
        QIcon icon;
        int status = 0;
    };

    if (m_updatingDeviceList)
        return;
    m_updatingDeviceList = true;

    const QString targetId = m_pendingDeviceId.isEmpty() ? m_currentDeviceId : m_pendingDeviceId;

    QVector<Entry> entries;
    entries.reserve(m_devicesModel->rowCount());
    for (int row = 0; row < m_devicesModel->rowCount(); ++row) {
        const QModelIndex index = m_devicesModel->index(row, 0);
        Entry entry;
        entry.id = m_devicesModel->data(index, DevicesModel::IdModelRole).toString();
        entry.name = m_devicesModel->data(index, DevicesModel::NameModelRole).toString();
        if (entry.name.isEmpty())
            entry.name = entry.id;
        entry.icon = m_devicesModel->data(index, DevicesModel::IconModelRole).value<QIcon>();
        entry.status = m_devicesModel->data(index, DevicesModel::StatusModelRole).toInt();
        entry.statusTip = m_devicesModel->data(index, Qt::ToolTipRole).toString();
        entries.append(entry);
    }

    QCollator collator;
    collator.setNumericMode(true);
    std::sort(entries.begin(), entries.end(), [&collator](const Entry &left, const Entry &right) {
        if (left.status != right.status)
            return left.status > right.status;
        return collator.compare(left.name, right.name) < 0;
    });

    m_deviceModel->clear();

    int lastStatus = -1;
    for (const Entry &entry : entries) {
        if (entry.status != lastStatus) {
            lastStatus = entry.status;
            auto *header = new DStandardItem(groupLabelForStatus(entry.status));
            header->setSelectable(false);
            header->setFontSize(DFontSizeManager::T8);
            header->setTextColorRole(DPalette::TextTips);
            m_deviceModel->appendRow(header);
        }

        auto *item = new DStandardItem(entry.icon, entry.name);
        item->setData(entry.id, Qt::UserRole);
        if (!entry.statusTip.isEmpty()) {
            // DStandardItem owns list actions through its ActionList QVariant.
            auto *statusAction = new DViewItemAction;
            statusAction->setText(entry.statusTip);
            statusAction->setFontSize(DFontSizeManager::T8);
            statusAction->setTextColorRole(DPalette::TextTips);
            item->setTextActionList({statusAction});
        }
        m_deviceModel->appendRow(item);
    }

    if (entries.isEmpty()) {
        auto *empty = new DStandardItem(QStringLiteral("未找到设备"));
        empty->setSelectable(false);
        empty->setFontSize(DFontSizeManager::T8);
        empty->setTextColorRole(DPalette::TextTips);
        m_deviceModel->appendRow(empty);
    }

    const QModelIndex targetIndex = findDeviceIndex(targetId);
    if (targetIndex.isValid()) {
        m_deviceList->setCurrentIndex(targetIndex);
        m_deviceList->scrollTo(targetIndex);
    }

    m_updatingDeviceList = false;

    if (!targetId.isEmpty()) {
        if (targetIndex.isValid()) {
            if (!m_pendingDeviceId.isEmpty()) {
                const QString pluginId = m_pendingPluginId;
                m_pendingDeviceId.clear();
                m_pendingPluginId.clear();
                setDevice(targetId);
                if (!pluginId.isEmpty())
                    openPluginConfig(pluginId);
            } else if (!m_currentDevice) {
                setDevice(targetId);
            }
        } else if (targetId == m_currentDeviceId) {
            clearDevice();
        }
    }
}

void SettingsWindow::deviceSelectionChanged(const QModelIndex &previous)
{
    Q_UNUSED(previous)
    if (m_updatingDeviceList)
        return;

    const QModelIndex current = m_deviceList->currentIndex();
    if (!current.isValid())
        return;

    const QString deviceId = m_deviceModel->data(current, Qt::UserRole).toString();
    if (deviceId.isEmpty())
        return;

    m_pendingDeviceId.clear();
    m_pendingPluginId.clear();
    setDevice(deviceId);
}

void SettingsWindow::setRenameMode(bool editing)
{
    m_announcedNameLabel->setVisible(!editing);
    m_renameEditButton->setVisible(!editing);
    m_announcedNameEdit->setVisible(editing);
    m_renameSaveButton->setVisible(editing);
    if (editing) {
        m_announcedNameEdit->setText(m_announcedName);
        m_announcedNameEdit->setFocus();
    }
}

void SettingsWindow::renameDevice()
{
    if (!m_daemonAvailable)
        return;
    setRenameMode(true);
}

void SettingsWindow::saveAnnouncedName()
{
    if (!m_daemonAvailable)
        return;
    const QString name = m_announcedNameEdit->text().trimmed();
    if (name.isEmpty())
        return;

    m_announcedName = name;
    m_announcedNameLabel->setText(name);
    setRenameMode(false);
    m_daemon->setAnnouncedName(name);
}

void SettingsWindow::updateAnnouncedName(const QString &name)
{
    m_announcedName = name;
    m_announcedNameLabel->setText(name);
    if (!m_announcedNameEdit->hasFocus())
        m_announcedNameEdit->setText(name);
    m_renameEditButton->setEnabled(true);
    m_daemonAvailable = true;
}

void SettingsWindow::refreshDevices()
{
    m_messageLabel->hide();
    m_daemon->forceOnNetworkChange();
}

void SettingsWindow::updateLinkProviders(const QStringList &providers)
{
    const bool show = providers.size() > 1;
    m_linkProvidersLabel->setVisible(show);
    m_linkProvidersList->setVisible(show);

    m_updatingLinkProviders = true;
    m_linkProvidersModel->clear();
    if (!show) {
        m_updatingLinkProviders = false;
        return;
    }

    for (const QString &provider : providers) {
        const QStringList parts = provider.split(QLatin1Char('|'));
        if (parts.size() < 2)
            continue;
        auto *item = new DStandardItem(displayNameForLinkProvider(parts.at(0)));
        item->setData(parts.at(0), Qt::UserRole);
        item->setCheckable(true);
        item->setCheckState(parts.at(1) == QLatin1String("enabled") ? Qt::Checked : Qt::Unchecked);
        m_linkProvidersModel->appendRow(item);
    }
    int rowHeight = 0;
    if (m_linkProvidersModel->rowCount() > 0)
        rowHeight = m_linkProvidersList->sizeHintForIndex(m_linkProvidersModel->index(0, 0)).height();
    if (rowHeight > 0)
        m_linkProvidersList->setFixedHeight(m_linkProvidersModel->rowCount() * rowHeight + 2 * m_linkProvidersList->frameWidth());
    m_updatingLinkProviders = false;
}

void SettingsWindow::deviceNameChanged(const QString &name)
{
    m_deviceNameLabel->setText(name);
}

void SettingsWindow::setMessage(const QString &message)
{
    m_messageLabel->setText(message);
    m_messageLabel->setVisible(!message.isEmpty());
}

void SettingsWindow::pairingFailed(const QString &error)
{
    setMessage(error.isEmpty() ? QStringLiteral("配对失败") : QStringLiteral("配对失败：%1").arg(error));
}

void SettingsWindow::setDevice(const QString &deviceId)
{
    if (deviceId.isEmpty() || (deviceId == m_currentDeviceId && m_currentDevice))
        return;

    delete m_currentDevice;
    delete m_lockDevice;
    delete m_shareDevice;
    m_currentDevice = new DeviceDbusInterface(deviceId, this);
    m_lockDevice = new LockDeviceDbusInterface(deviceId, this);
    m_shareDevice = new ShareDbusInterface(deviceId, this);
    m_currentDeviceId = deviceId;
    m_pluginConfigFile = KdeConnectConfig::instance().deviceConfigDir(deviceId).absoluteFilePath(QStringLiteral("config"));

    connect(m_currentDevice, &DeviceDbusInterface::pairStateChanged, this, &SettingsWindow::updatePairStateFromSignal);
    connect(m_currentDevice, &DeviceDbusInterface::reachableChangedProxy, this, &SettingsWindow::rebuildControlList);
    connect(m_currentDevice, &DeviceDbusInterface::pairingFailed, this, &SettingsWindow::pairingFailed);
    connect(m_currentDevice, &DeviceDbusInterface::pluginsChanged, this, &SettingsWindow::rebuildPluginList);
    connect(m_currentDevice, &DeviceDbusInterface::pluginsChanged, this, &SettingsWindow::rebuildControlList);
    connect(m_currentDevice, &DeviceDbusInterface::nameChanged, this, &SettingsWindow::deviceNameChanged);
    connect(m_lockDevice, &LockDeviceDbusInterface::lockedChangedProxy, this, &SettingsWindow::rebuildControlList);

    m_deviceNameLabel->setText(m_currentDevice->name());
    m_messageLabel->hide();
    m_verificationKeyLabel->hide();
    m_stack->setCurrentIndex(1);

    updatePairStateFromSignal(m_currentDevice->pairState());
    rebuildPluginList();
    rebuildControlList();
    expandToContents();
}

void SettingsWindow::clearDevice()
{
    delete m_currentDevice;
    delete m_lockDevice;
    delete m_shareDevice;
    m_currentDevice = nullptr;
    m_lockDevice = nullptr;
    m_shareDevice = nullptr;
    m_currentDeviceId.clear();
    m_pluginConfigFile.clear();
    m_controlModel->clear();
    m_controlHintLabel->hide();
    m_stack->setCurrentIndex(0);
}

void SettingsWindow::updatePairControls(int state)
{
    const PairState pairState = static_cast<PairState>(state);
    m_acceptButton->setVisible(pairState == PairState::RequestedByPeer);
    m_rejectButton->setVisible(pairState == PairState::RequestedByPeer);
    m_cancelButton->setVisible(pairState == PairState::Requested);
    m_pairButton->setVisible(pairState == PairState::NotPaired);
    m_unpairButton->setVisible(pairState == PairState::Paired);
    m_pingButton->setVisible(pairState == PairState::Paired);
    m_pairingProgress->setVisible(pairState == PairState::Requested);
    m_verificationKeyLabel->setVisible(pairState == PairState::Requested || pairState == PairState::RequestedByPeer);

    switch (pairState) {
    case PairState::Paired:
        m_statusLabel->setText(QStringLiteral("（已配对）"));
        break;
    case PairState::NotPaired:
        m_statusLabel->setText(QStringLiteral("（未配对）"));
        break;
    case PairState::RequestedByPeer:
        m_statusLabel->setText(QStringLiteral("（收到配对请求）"));
        break;
    case PairState::Requested:
        m_statusLabel->setText(QStringLiteral("（等待确认）"));
        break;
    }

    if (m_currentDevice && (pairState == PairState::Requested || pairState == PairState::RequestedByPeer))
        m_verificationKeyLabel->setText(QStringLiteral("配对密钥：%1").arg(m_currentDevice->verificationKey()));

    rebuildControlList();
}

void SettingsWindow::updatePairStateFromSignal(int state)
{
    if (!m_currentDevice)
        return;
    updatePairControls(state);
}

void SettingsWindow::rebuildPluginList()
{
    if (m_updatingPlugins)
        return;
    m_updatingPlugins = true;

    m_pluginModel->clear();

    if (!m_currentDevice) {
        m_updatingPlugins = false;
        return;
    }

    const QStringList supported = m_currentDevice->supportedPlugins();
    QVector<KPluginMetaData> available;
    for (const KPluginMetaData &metadata : m_pluginMetadata) {
        if (supported.contains(metadata.pluginId()))
            available.append(metadata);
    }

    std::sort(available.begin(), available.end(), [](const KPluginMetaData &left, const KPluginMetaData &right) {
        return left.name().localeAwareCompare(right.name()) < 0;
    });

    if (available.isEmpty()) {
        auto *empty = new DStandardItem(QStringLiteral("此设备没有可用的插件"));
        empty->setSelectable(false);
        empty->setFontSize(DFontSizeManager::T8);
        empty->setTextColorRole(DPalette::TextTips);
        m_pluginModel->appendRow(empty);
        m_updatingPlugins = false;
        return;
    }

    QSettings pluginStates(m_pluginConfigFile, QSettings::IniFormat);
    pluginStates.beginGroup(QStringLiteral("Plugins"));

    for (const KPluginMetaData &metadata : available) {
        const QString pluginId = metadata.pluginId();
        const QString enabledKey = pluginId + QStringLiteral("Enabled");
        const bool enabled = pluginStates.contains(enabledKey) ? pluginStates.value(enabledKey).toBool() : metadata.isEnabledByDefault();

        QIcon icon = Dtk::Gui::DIconTheme::findQIcon(metadata.iconName());
        if (icon.isNull())
            icon = Dtk::Gui::DIconTheme::findQIcon(QStringLiteral("application-x-executable"));
        auto *item = new DStandardItem(icon, metadata.name());
        item->setData(pluginId, Qt::UserRole);
        item->setCheckable(true);
        item->setCheckState(enabled ? Qt::Checked : Qt::Unchecked);

        if (!metadata.description().isEmpty()) {
            // Do not delete or reparent these actions separately: the item owns them.
            auto *descriptionAction = new DViewItemAction;
            descriptionAction->setText(metadata.description());
            descriptionAction->setFontSize(DFontSizeManager::T8);
            descriptionAction->setTextColorRole(DPalette::TextTips);
            item->setTextActionList({descriptionAction});
        }

        if (hasPluginConfig(pluginId)) {
            auto *configAction = new DViewItemAction(Qt::AlignVCenter, QSize(), QSize(), true);
            configAction->setText(QStringLiteral("配置"));
            configAction->setFontSize(DFontSizeManager::T8);
            configAction->setTextColorRole(DPalette::TextLively);
            configAction->setToolTip(QStringLiteral("配置此插件"));
            item->setActionList(Qt::RightEdge, {configAction});
            connect(configAction, &QAction::triggered, this, [this, pluginId]() {
                openPluginConfig(pluginId);
            });
        }

        m_pluginModel->appendRow(item);
    }

    pluginStates.endGroup();
    m_updatingPlugins = false;
}

void SettingsWindow::openPluginConfig(const QString &pluginId)
{
    if (!m_currentDevice || pluginId.isEmpty())
        return;
    showPluginConfiguration();
    openPluginConfigDialog(m_currentDeviceId, pluginId, this);
}

void SettingsWindow::showPluginConfiguration()
{
    if (!m_currentDevice)
        return;
    m_stack->setCurrentIndex(2);
    expandToContents();
}

void SettingsWindow::showControlPage()
{
    m_stack->setCurrentIndex(m_currentDevice ? 1 : 0);
    expandToContents();
}

void SettingsWindow::expandToContents()
{
    const QSize minimum = minimumSizeHint();
    if (minimum.isValid())
        setMinimumSize(minimum);
    const QSize hint = sizeHint();
    if (hint.isValid())
        resize(size().expandedTo(hint));
}

void SettingsWindow::rebuildControlList()
{
    if (!m_controlModel)
        return;

    m_controlModel->clear();

    if (!m_currentDevice) {
        m_controlHintLabel->hide();
        m_controlList->hide();
        return;
    }

    if (!m_currentDevice->isPaired() || !m_currentDevice->isReachable()) {
        m_controlHintLabel->setText(m_currentDevice->isPaired()
                                        ? QStringLiteral("设备当前不可达。")
                                        : QStringLiteral("设备尚未配对，配对后才能使用远程控制。"));
        m_controlHintLabel->show();
        m_controlList->hide();
        return;
    }

    const QStringList loaded = m_currentDevice->loadedPlugins();
    auto addAction = [this](const QString &actionId,
                            const QString &title,
                            const QString &description,
                            const QString &iconName) {
        QIcon icon = DIconTheme::findQIcon(iconName);
        if (icon.isNull())
            icon = DIconTheme::findQIcon(QStringLiteral("application-x-executable"));
        auto *item = new DStandardItem(icon, title);
        item->setData(actionId, Qt::UserRole);
        if (!description.isEmpty()) {
            auto *descriptionAction = new DViewItemAction;
            descriptionAction->setText(description);
            descriptionAction->setFontSize(DFontSizeManager::T8);
            descriptionAction->setTextColorRole(DPalette::TextTips);
            item->setTextActionList({descriptionAction});
        }
        m_controlModel->appendRow(item);
    };

    const QString deviceType = m_currentDevice->type();

    if (loaded.contains(QStringLiteral("kdeconnect_mprisremote")))
        addAction(QStringLiteral("multimedia"), QStringLiteral("多媒体控制"),
                  QStringLiteral("远程控制设备上的音乐和视频"), QStringLiteral("media-playback-start"));

    if (loaded.contains(QStringLiteral("kdeconnect_notifications")))
        addAction(QStringLiteral("notifications"), QStringLiteral("通知"),
                  QStringLiteral("查看设备上的通知"), QStringLiteral("bell"));

    if (loaded.contains(QStringLiteral("kdeconnect_remotecontrol"))
            || loaded.contains(QStringLiteral("kdeconnect_remotekeyboard")))
        addAction(QStringLiteral("remoteinput"), QStringLiteral("远程输入"),
                  QStringLiteral("用触控板和键盘控制设备"), QStringLiteral("input-keyboard-symbolic"));

    if (loaded.contains(QStringLiteral("kdeconnect_remotecommands")))
        addAction(QStringLiteral("runcommand"), QStringLiteral("运行命令"),
                  QStringLiteral("执行设备上配置的命令"), QStringLiteral("system-run"));

    if ((loaded.contains(QStringLiteral("kdeconnect_remotecontrol"))
             || loaded.contains(QStringLiteral("kdeconnect_remotekeyboard")))
            && deviceType != QLatin1String("phone") && deviceType != QLatin1String("tablet"))
        addAction(QStringLiteral("presentation"), QStringLiteral("演示遥控"),
                  QStringLiteral("控制演示文稿的上一页、下一页和全屏"), QStringLiteral("view-presentation"));

    if (loaded.contains(QStringLiteral("kdeconnect_remotesystemvolume")))
        addAction(QStringLiteral("volume"), QStringLiteral("音量控制"),
                  QStringLiteral("调整设备上的音频输出"), QStringLiteral("audio-volume-high"));

    if (loaded.contains(QStringLiteral("kdeconnect_findmyphone")))
        addAction(QStringLiteral("findmyphone"), QStringLiteral("查找此设备"),
                  QStringLiteral("让设备播放铃声，便于寻找"), QStringLiteral("find"));

    if (loaded.contains(QStringLiteral("kdeconnect_lockdevice"))) {
        const bool locked = m_lockDevice && m_lockDevice->isLocked();
        addAction(QStringLiteral("lockdevice"),
                  locked ? QStringLiteral("解锁设备") : QStringLiteral("锁定设备"),
                  QStringLiteral("锁定或解锁设备屏幕"), QStringLiteral("lock"));
    }

    if (loaded.contains(QStringLiteral("kdeconnect_clipboard")))
        addAction(QStringLiteral("clipboard"), QStringLiteral("发送剪贴板"),
                  QStringLiteral("将本机剪贴板内容发送到设备"), QStringLiteral("edit-paste"));

    if (loaded.contains(QStringLiteral("kdeconnect_share")))
        addAction(QStringLiteral("share"), QStringLiteral("分享文件"),
                  QStringLiteral("选择文件并发送到设备"), QStringLiteral("document-send"));

    if (loaded.contains(QStringLiteral("kdeconnect_sftp")))
        addAction(QStringLiteral("sftp"), QStringLiteral("浏览此设备"),
                  QStringLiteral("浏览设备上的文件"), QStringLiteral("system-file-manager"));

    if (loaded.contains(QStringLiteral("kdeconnect_sms")))
        addAction(QStringLiteral("sms"), QStringLiteral("短信"),
                  QStringLiteral("在设备上打开短信应用"), QStringLiteral("mail-message-new"));

    if (loaded.contains(QStringLiteral("kdeconnect_virtualmonitor")))
        addAction(QStringLiteral("virtualmonitor"), QStringLiteral("使用设备作为外接监视器"),
                  QStringLiteral("将设备作为本机的扩展显示器"), QStringLiteral("computer"));

    if (m_controlModel->rowCount() == 0) {
        m_controlHintLabel->setText(QStringLiteral("此设备没有可用的远程控制项。"));
        m_controlHintLabel->show();
        m_controlList->hide();
    } else {
        m_controlHintLabel->hide();
        m_controlList->show();
    }
}

void SettingsWindow::invokeControlAction(const QString &action)
{
    if (!m_currentDevice || action.isEmpty())
        return;

    if (action == QLatin1String("multimedia")) {
        PluginControlDialogs::openMultimediaControl(m_currentDeviceId, this);
    } else if (action == QLatin1String("notifications")) {
        PluginControlDialogs::openNotifications(m_currentDeviceId, this);
    } else if (action == QLatin1String("remoteinput")) {
        PluginControlDialogs::openRemoteInput(m_currentDeviceId, this);
    } else if (action == QLatin1String("runcommand")) {
        PluginControlDialogs::openRunCommands(m_currentDeviceId, this);
    } else if (action == QLatin1String("presentation")) {
        PluginControlDialogs::openPresentationRemote(m_currentDeviceId, this);
    } else if (action == QLatin1String("volume")) {
        PluginControlDialogs::openVolumeControl(m_currentDeviceId, this);
    } else if (action == QLatin1String("findmyphone")) {
        m_currentDevice->pluginCall(QStringLiteral("findmyphone"), QStringLiteral("ring"));
    } else if (action == QLatin1String("clipboard")) {
        m_currentDevice->pluginCall(QStringLiteral("clipboard"), QStringLiteral("sendClipboard"));
    } else if (action == QLatin1String("lockdevice")) {
        if (m_lockDevice)
            m_lockDevice->setIsLocked(!m_lockDevice->isLocked());
    } else if (action == QLatin1String("share")) {
        const QString file = QFileDialog::getOpenFileName(this, QStringLiteral("选择要分享的文件"));
        if (!file.isEmpty() && m_shareDevice)
            m_shareDevice->shareUrl(QUrl::fromLocalFile(file).toString());
    } else if (action == QLatin1String("sftp")) {
        m_currentDevice->pluginCall(QStringLiteral("sftp"), QStringLiteral("startBrowsing"));
    } else if (action == QLatin1String("sms")) {
        m_currentDevice->pluginCall(QStringLiteral("sms"), QStringLiteral("launchApp"));
    } else if (action == QLatin1String("virtualmonitor")) {
        VirtualmonitorDbusInterface monitor(m_currentDeviceId, this);
        QDBusPendingReply<bool> reply = monitor.requestVirtualMonitor();
        reply.waitForFinished();
        if (reply.isError() || !reply.value()) {
            showWarningDialog(this, QStringLiteral("外接显示器"),
                              QStringLiteral("无法启动外接显示器会话。请确认本机和设备都支持外接显示器功能。"));
        }
    }
}
