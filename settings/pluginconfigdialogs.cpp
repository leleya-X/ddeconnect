/*
 * SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "pluginconfigdialogs.h"

#include "core/kdeconnectpluginconfig.h"
#include "notifyingapplicationmodel.h"

#include <DDialog>
#include <DCheckBox>
#include <DGroupBox>
#include <DHeaderView>
#include <DLabel>
#include <DMenu>
#include <DPushButton>
#include <DRadioButton>
#include <DSpinBox>
#include <DStandardItem>
#include <DTableView>
#include <DWidget>
#include <DFileDialog>
#include <DLineEdit>

#include <QAction>
#include <QAudioOutput>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMediaPlayer>
#include <QRegularExpression>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QUuid>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

DWIDGET_USE_NAMESPACE

namespace
{
const QString kClipboardPlugin = QStringLiteral("kdeconnect_clipboard");
const QString kFindThisDevicePlugin = QStringLiteral("kdeconnect_findthisdevice");
const QString kPauseMusicPlugin = QStringLiteral("kdeconnect_pausemusic");
const QString kRunCommandPlugin = QStringLiteral("kdeconnect_runcommand");
const QString kSendNotificationsPlugin = QStringLiteral("kdeconnect_sendnotifications");
const QString kSharePlugin = QStringLiteral("kdeconnect_share");

QString normalizePluginId(const QString &pluginId)
{
    QString id = pluginId;
    const QString configPrefix = QStringLiteral("kdeconnect/kcms/");
    if (id.startsWith(configPrefix))
        id.remove(0, configPrefix.size());
    if (id.endsWith(QStringLiteral("_config")))
        id.chop(7);
    return id;
}

bool isKnownConfigPlugin(const QString &pluginId)
{
    const QString id = normalizePluginId(pluginId);
    return id == kClipboardPlugin || id == kFindThisDevicePlugin || id == kPauseMusicPlugin || id == kRunCommandPlugin ||
        id == kSendNotificationsPlugin || id == kSharePlugin;
}

QString configDialogTitle(const QString &pluginId)
{
    const QString id = normalizePluginId(pluginId);
    if (id == kClipboardPlugin)
        return QStringLiteral("剪贴板");
    if (id == kFindThisDevicePlugin)
        return QStringLiteral("查找此设备");
    if (id == kPauseMusicPlugin)
        return QStringLiteral("通话时暂停媒体");
    if (id == kRunCommandPlugin)
        return QStringLiteral("运行命令");
    if (id == kSendNotificationsPlugin)
        return QStringLiteral("同步通知");
    if (id == kSharePlugin)
        return QStringLiteral("接收文件");
    return {};
}

QString defaultRingtone()
{
    const QStringList soundDirs = QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation);
    for (const QString &dir : soundDirs) {
        const QString candidate = QDir(dir).filePath(QStringLiteral("sounds/Oxygen-Im-Phone-Ring.ogg"));
        if (QFileInfo::exists(candidate))
            return candidate;
    }
    return {};
}

QString defaultDownloadDirectory()
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    return path.isEmpty() ? QDir::homePath() : path;
}

void playSoundFile(const QString &path, DWidget *parent)
{
    if (path.isEmpty() || !QFileInfo::exists(path))
        return;

    auto *player = new QMediaPlayer(parent);
    auto *output = new QAudioOutput(player);
    output->setVolume(0.8f);
    player->setAudioOutput(output);
    player->setSource(QUrl::fromLocalFile(path));
    QObject::connect(player, &QMediaPlayer::playbackStateChanged, player, [player](QMediaPlayer::PlaybackState state) {
        if (state == QMediaPlayer::StoppedState)
            player->deleteLater();
    });
    player->play();
}

class PluginConfigPage : public DWidget
{
public:
    explicit PluginConfigPage(KdeConnectPluginConfig *config, DWidget *parent = nullptr)
        : DWidget(parent)
        , m_config(config)
    {
    }
    ~PluginConfigPage() override = default;

    virtual void load() = 0;
    virtual void save() = 0;
    virtual void resetDefaults() = 0;

protected:
    KdeConnectPluginConfig *m_config = nullptr;
};

class PathRequester : public DWidget
{
public:
    enum class Mode {
        File,
        Directory,
    };

    PathRequester(DWidget *parent, const QString &title, const QString &filter, Mode mode)
        : DWidget(parent)
        , m_title(title)
        , m_filter(filter)
        , m_mode(mode)
    {
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(6);
        m_edit = new DLineEdit(this);
        layout->addWidget(m_edit, 1);
        m_button = new DPushButton(QStringLiteral("浏览…"), this);
        layout->addWidget(m_button);
        connect(m_button, &DPushButton::clicked, this, [this]() {
            browse();
        });
    }

    QString text() const
    {
        return m_edit->text();
    }

    void setText(const QString &text)
    {
        m_edit->setText(text);
    }

private:
    void browse()
    {
        QString startDir = QDir::homePath();
        const QString current = m_edit->text().trimmed();
        if (!current.isEmpty()) {
            const QFileInfo info(current);
            if (m_mode == Mode::Directory && info.isDir())
                startDir = current;
            else if (info.absoluteDir().exists())
                startDir = info.absolutePath();
        }

        DFileDialog dialog(this, m_title, startDir, m_filter);
        if (m_mode == Mode::Directory) {
            dialog.setFileMode(DFileDialog::Directory);
            dialog.setOption(DFileDialog::ShowDirsOnly, true);
        } else {
            dialog.setFileMode(DFileDialog::ExistingFile);
            dialog.setAcceptMode(DFileDialog::AcceptOpen);
        }

        if (dialog.exec() != DFileDialog::Accepted || dialog.selectedFiles().isEmpty())
            return;
        m_edit->setText(dialog.selectedFiles().constFirst());
    }

    DLineEdit *m_edit = nullptr;
    DPushButton *m_button = nullptr;
    QString m_title;
    QString m_filter;
    Mode m_mode = Mode::File;
};

class ClipboardPage : public PluginConfigPage
{
public:
    explicit ClipboardPage(KdeConnectPluginConfig *config, DWidget *parent = nullptr)
        : PluginConfigPage(config, parent)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(12, 12, 12, 12);

        auto *group = new DGroupBox(QStringLiteral("自动同步"), this);
        auto *groupLayout = new QVBoxLayout(group);
        m_autoShare = new DCheckBox(QStringLiteral("自动同步此设备的剪贴板"), group);
        m_passwords = new DCheckBox(QStringLiteral("包括密码（按照密码管理器的标记）"), group);
        groupLayout->addWidget(m_autoShare);
        groupLayout->addWidget(m_passwords);
        layout->addWidget(group);

        connect(m_autoShare, &DCheckBox::toggled, this, [this](bool checked) {
            m_passwords->setEnabled(checked);
        });
    }

    void load() override
    {
        const bool autoShare = m_config->getBool(QStringLiteral("autoShare"), m_config->getBool(QStringLiteral("sendUnknown"), true));
        const bool passwords = m_config->getBool(QStringLiteral("sendPassword"), true);
        m_autoShare->setChecked(autoShare);
        m_passwords->setChecked(passwords);
        m_passwords->setEnabled(autoShare);
    }

    void save() override
    {
        m_config->set(QStringLiteral("autoShare"), m_autoShare->isChecked());
        m_config->set(QStringLiteral("sendPassword"), m_passwords->isChecked());
    }

    void resetDefaults() override
    {
        m_autoShare->setChecked(true);
        m_passwords->setChecked(true);
        m_passwords->setEnabled(true);
    }

private:
    DCheckBox *m_autoShare = nullptr;
    DCheckBox *m_passwords = nullptr;
};

class FindThisDevicePage : public PluginConfigPage
{
public:
    explicit FindThisDevicePage(KdeConnectPluginConfig *config, DWidget *parent = nullptr)
        : PluginConfigPage(config, parent)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(12, 12, 12, 12);

        auto *group = new DGroupBox(QStringLiteral("发现工具"), this);
        auto *groupLayout = new QVBoxLayout(group);
        groupLayout->addWidget(new DLabel(QStringLiteral("要播放的声音："), group));

        auto *pathRow = new QHBoxLayout;
        m_path = new PathRequester(group, QStringLiteral("选择提示音"), QStringLiteral("音频文件 (*.ogg *.wav *.mp3 *.flac);;所有文件 (*)"), PathRequester::Mode::File);
        pathRow->addWidget(m_path, 1);
        m_playButton = new DPushButton(QStringLiteral("播放"), group);
        pathRow->addWidget(m_playButton);
        groupLayout->addLayout(pathRow);
        layout->addWidget(group);

        connect(m_playButton, &DPushButton::clicked, this, [this]() {
            playSoundFile(m_path->text(), this);
        });
    }

    void load() override
    {
        m_path->setText(m_config->getString(QStringLiteral("ringtone"), defaultRingtone()));
    }

    void save() override
    {
        m_config->set(QStringLiteral("ringtone"), m_path->text());
    }

    void resetDefaults() override
    {
        m_path->setText(defaultRingtone());
    }

private:
    PathRequester *m_path = nullptr;
    DPushButton *m_playButton = nullptr;
};

class PauseMusicPage : public PluginConfigPage
{
public:
    explicit PauseMusicPage(KdeConnectPluginConfig *config, DWidget *parent = nullptr)
        : PluginConfigPage(config, parent)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(12, 12, 12, 12);

        auto *conditionGroup = new DGroupBox(QStringLiteral("条件"), this);
        auto *conditionLayout = new QVBoxLayout(conditionGroup);
        m_ringing = new DRadioButton(QStringLiteral("手机一响就暂停"), conditionGroup);
        m_talking = new DRadioButton(QStringLiteral("仅在通话过程中暂停"), conditionGroup);
        conditionLayout->addWidget(m_ringing);
        conditionLayout->addWidget(m_talking);
        layout->addWidget(conditionGroup);

        auto *actionGroup = new DGroupBox(QStringLiteral("动作"), this);
        auto *actionLayout = new QVBoxLayout(actionGroup);
        m_pause = new DCheckBox(QStringLiteral("暂停媒体播放器"), actionGroup);
        m_mute = new DCheckBox(QStringLiteral("静音系统声音"), actionGroup);
        m_resume = new DCheckBox(QStringLiteral("通话结束后自动恢复媒体播放"), actionGroup);
        actionLayout->addWidget(m_pause);
        actionLayout->addWidget(m_mute);
        actionLayout->addWidget(m_resume);
        layout->addWidget(actionGroup);
    }

    void load() override
    {
        const bool talking = m_config->getBool(QStringLiteral("conditionTalking"), false);
        m_talking->setChecked(talking);
        m_ringing->setChecked(!talking);
        m_pause->setChecked(m_config->getBool(QStringLiteral("actionPause"), true));
        m_mute->setChecked(m_config->getBool(QStringLiteral("actionMute"), false));
        m_resume->setChecked(m_config->getBool(QStringLiteral("actionResume"), true));
    }

    void save() override
    {
        m_config->set(QStringLiteral("conditionTalking"), m_talking->isChecked());
        m_config->set(QStringLiteral("actionPause"), m_pause->isChecked());
        m_config->set(QStringLiteral("actionMute"), m_mute->isChecked());
        m_config->set(QStringLiteral("actionResume"), m_resume->isChecked());
    }

    void resetDefaults() override
    {
        m_ringing->setChecked(true);
        m_talking->setChecked(false);
        m_pause->setChecked(true);
        m_mute->setChecked(false);
        m_resume->setChecked(true);
    }

private:
    DRadioButton *m_ringing = nullptr;
    DRadioButton *m_talking = nullptr;
    DCheckBox *m_pause = nullptr;
    DCheckBox *m_mute = nullptr;
    DCheckBox *m_resume = nullptr;
};

class SharePage : public PluginConfigPage
{
public:
    explicit SharePage(KdeConnectPluginConfig *config, DWidget *parent = nullptr)
        : PluginConfigPage(config, parent)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(12, 12, 12, 12);

        auto *group = new DGroupBox(QStringLiteral("接收"), this);
        auto *groupLayout = new QVBoxLayout(group);
        groupLayout->addWidget(new DLabel(QStringLiteral("保存文件到："), group));
        m_path = new PathRequester(group, QStringLiteral("选择接收目录"), QString(), PathRequester::Mode::Directory);
        groupLayout->addWidget(m_path);
        auto *comment = new DLabel(QStringLiteral("%1 在路径中会被替换为具体设备名称。"), group);
        comment->setWordWrap(true);
        groupLayout->addWidget(comment);
        layout->addWidget(group);
    }

    void load() override
    {
        m_path->setText(m_config->getString(QStringLiteral("incoming_path"), defaultDownloadDirectory()));
    }

    void save() override
    {
        m_config->set(QStringLiteral("incoming_path"), m_path->text());
    }

    void resetDefaults() override
    {
        m_path->setText(defaultDownloadDirectory());
    }

private:
    PathRequester *m_path = nullptr;
};

class RunCommandPage : public PluginConfigPage
{
public:
    explicit RunCommandPage(KdeConnectPluginConfig *config, DWidget *parent = nullptr)
        : PluginConfigPage(config, parent)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(12, 12, 12, 12);

        m_model = new QStandardItemModel(this);
        m_model->setHorizontalHeaderLabels(QStringList{QStringLiteral("名称"), QStringLiteral("命令")});
        m_table = new DTableView(this);
        m_table->setModel(m_model);
        m_table->setSelectionBehavior(DTableView::SelectRows);
        m_table->setMinimumHeight(260);
        m_table->setMinimumWidth(560);
        m_table->verticalHeader()->hide();
        m_table->horizontalHeader()->setStretchLastSection(true);
        layout->addWidget(m_table, 1);

        auto *buttonRow = new QHBoxLayout;
        auto *exportButton = new DPushButton(QStringLiteral("导出"), this);
        auto *importButton = new DPushButton(QStringLiteral("导入"), this);
        auto *samplesButton = new DPushButton(QStringLiteral("示例命令"), this);
        m_menu = new DMenu(samplesButton);
        samplesButton->setMenu(m_menu);
        buttonRow->addWidget(exportButton);
        buttonRow->addWidget(importButton);
        buttonRow->addStretch();
        buttonRow->addWidget(samplesButton);
        layout->addLayout(buttonRow);

        addSampleCommand(QStringLiteral("关机"), QStringLiteral("systemctl poweroff"));
        addSampleCommand(QStringLiteral("重启"), QStringLiteral("systemctl reboot"));
        addSampleCommand(QStringLiteral("挂起"), QStringLiteral("systemctl suspend"));
        addSampleCommand(QStringLiteral("锁屏"), QStringLiteral("loginctl lock-session"));
        addSampleCommand(QStringLiteral("解锁屏幕"), QStringLiteral("loginctl unlock-session"));

        connect(exportButton, &DPushButton::clicked, this, [this]() {
            exportCommands();
        });
        connect(importButton, &DPushButton::clicked, this, [this]() {
            importCommands();
        });
        connect(m_model, &QAbstractItemModel::dataChanged, this, [this](const QModelIndex &, const QModelIndex &bottomRight) {
            if (bottomRight.row() != m_model->rowCount() - 1)
                return;
            const bool empty = m_model->item(bottomRight.row(), 0)->text().isEmpty() && m_model->item(bottomRight.row(), 1)->text().isEmpty();
            if (!empty)
                insertRow(m_model->rowCount(), QString(), QString());
        });
    }

    void load() override
    {
        m_model->removeRows(0, m_model->rowCount());

        const QByteArray data = m_config->getByteArray(QStringLiteral("commands"), QByteArrayLiteral("{}"));
        const QJsonDocument document = QJsonDocument::fromJson(data);
        if (document.isObject()) {
            const QJsonObject object = document.object();
            const QStringList keys = object.keys();
            for (const QString &key : keys) {
                const QJsonObject entry = object.value(key).toObject();
                insertRow(m_model->rowCount(), entry.value(QStringLiteral("name")).toString(), entry.value(QStringLiteral("command")).toString(), key);
            }
        }
        m_model->sort(0);
        insertRow(m_model->rowCount(), QString(), QString());
    }

    void save() override
    {
        QJsonObject object;
        for (int row = 0; row < m_model->rowCount(); ++row) {
            QStandardItem *nameItem = m_model->item(row, 0);
            QStandardItem *commandItem = m_model->item(row, 1);
            const QString name = nameItem->text().trimmed();
            const QString command = commandItem->text().trimmed();
            if (name.isEmpty() || command.isEmpty())
                continue;

            QString key = nameItem->data().toString();
            if (key.isEmpty()) {
                key = QUuid::createUuid().toString(QUuid::WithoutBraces);
                key.remove(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]")));
            }
            QJsonObject entry;
            entry.insert(QStringLiteral("name"), name);
            entry.insert(QStringLiteral("command"), command);
            object.insert(key, entry);
        }
        QJsonDocument document;
        document.setObject(object);
        m_config->set(QStringLiteral("commands"), document.toJson(QJsonDocument::Compact));
    }

    void resetDefaults() override
    {
        m_model->removeRows(0, m_model->rowCount());
        insertRow(0, QString(), QString());
    }

private:
    void addSampleCommand(const QString &name, const QString &command)
    {
        QAction *action = m_menu->addAction(name);
        connect(action, &QAction::triggered, this, [this, name, command]() {
            insertRow(0, name, command);
        });
    }

    void insertRow(int row, const QString &name, const QString &command, const QString &key = QString())
    {
        auto *nameItem = new DStandardItem(name);
        if (!key.isEmpty())
            nameItem->setData(key);
        auto *commandItem = new DStandardItem(command);
        m_model->insertRow(row, QList<QStandardItem *>{nameItem, commandItem});
    }

    void exportCommands()
    {
        DFileDialog dialog(this, QStringLiteral("导出命令"), QDir::homePath(), QStringLiteral("JSON (*.json)"));
        dialog.setAcceptMode(DFileDialog::AcceptSave);
        dialog.setFileMode(DFileDialog::AnyFile);
        dialog.setDefaultSuffix(QStringLiteral("json"));
        if (dialog.exec() != DFileDialog::Accepted || dialog.selectedFiles().isEmpty())
            return;
        QString path = dialog.selectedFiles().constFirst();
        if (!path.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive))
            path += QStringLiteral(".json");

        QJsonArray array;
        for (int row = 0; row < m_model->rowCount(); ++row) {
            const QString name = m_model->item(row, 0)->text().trimmed();
            const QString command = m_model->item(row, 1)->text().trimmed();
            if (name.isEmpty() || command.isEmpty())
                continue;
            QJsonObject entry;
            entry.insert(QStringLiteral("name"), name);
            entry.insert(QStringLiteral("command"), command);
            array.append(entry);
        }

        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
            return;
        file.write(QJsonDocument(array).toJson());
    }

    void importCommands()
    {
        DFileDialog dialog(this, QStringLiteral("导入命令"), QDir::homePath(), QStringLiteral("JSON (*.json)"));
        dialog.setFileMode(DFileDialog::ExistingFile);
        dialog.setAcceptMode(DFileDialog::AcceptOpen);
        if (dialog.exec() != DFileDialog::Accepted || dialog.selectedFiles().isEmpty())
            return;

        QFile file(dialog.selectedFiles().constFirst());
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            return;
        const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
        if (!document.isArray())
            return;

        m_model->removeRows(0, m_model->rowCount());
        const QJsonArray array = document.array();
        for (const QJsonValue &value : array) {
            const QJsonObject entry = value.toObject();
            insertRow(m_model->rowCount(), entry.value(QStringLiteral("name")).toString(), entry.value(QStringLiteral("command")).toString());
        }
        insertRow(m_model->rowCount(), QString(), QString());
    }

    QStandardItemModel *m_model = nullptr;
    DTableView *m_table = nullptr;
    DMenu *m_menu = nullptr;
};

class ApplicationListModel : public NotifyingApplicationModel
{
public:
    explicit ApplicationListModel(QObject *parent = nullptr)
        : NotifyingApplicationModel(parent)
    {
    }

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (orientation == Qt::Horizontal && role == Qt::DisplayRole) {
            if (section == 1)
                return QStringLiteral("应用");
            if (section == 2)
                return QStringLiteral("黑名单");
            return QVariant();
        }
        if (orientation == Qt::Horizontal && role == Qt::ToolTipRole) {
            if (section == 1)
                return QStringLiteral("发送通知的应用名称");
            if (section == 0)
                return QStringLiteral("是否同步该应用的通知");
            if (section == 2)
                return QStringLiteral("不发送的通知内容匹配表达式");
        }
        return NotifyingApplicationModel::headerData(section, orientation, role);
    }
};

class SendNotificationsPage : public PluginConfigPage
{
public:
    explicit SendNotificationsPage(KdeConnectPluginConfig *config, DWidget *parent = nullptr)
        : PluginConfigPage(config, parent)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(12, 12, 12, 12);

        auto *generalGroup = new DGroupBox(QStringLiteral("通用"), this);
        auto *generalLayout = new QVBoxLayout(generalGroup);
        m_persistent = new DCheckBox(QStringLiteral("仅同步持续性通知"), generalGroup);
        m_persistent->setToolTip(QStringLiteral("只同步超时时间为 0 的通知"));
        m_body = new DCheckBox(QStringLiteral("包含正文"), generalGroup);
        m_body->setToolTip(QStringLiteral("同步通知时把正文附加到摘要中"));
        m_icons = new DCheckBox(QStringLiteral("同步图标"), generalGroup);
        m_icons->setToolTip(QStringLiteral("尽可能同步发送通知的应用图标"));
        generalLayout->addWidget(m_persistent);
        generalLayout->addWidget(m_body);
        generalLayout->addWidget(m_icons);

        auto *urgencyRow = new QHBoxLayout;
        m_urgency = new DSpinBox(generalGroup);
        m_urgency->setRange(0, 2);
        m_urgency->setMaximumWidth(60);
        m_urgency->setToolTip(QStringLiteral("通知的最低紧急程度"));
        auto *urgencyLabel = new DLabel(QStringLiteral("最低紧急程度"), generalGroup);
        urgencyRow->addWidget(m_urgency);
        urgencyRow->addWidget(urgencyLabel);
        urgencyRow->addStretch();
        generalLayout->addLayout(urgencyRow);
        layout->addWidget(generalGroup);

        auto *applicationsGroup = new DGroupBox(QStringLiteral("应用"), this);
        auto *applicationsLayout = new QVBoxLayout(applicationsGroup);
        m_applicationModel = new ApplicationListModel(this);
        m_table = new DTableView(applicationsGroup);
        m_table->setModel(m_applicationModel);
        m_table->setIconSize(QSize(32, 32));
        m_table->setAlternatingRowColors(true);
        m_table->setShowGrid(false);
        m_table->setSortingEnabled(true);
        m_table->verticalHeader()->hide();
        m_table->horizontalHeader()->setSectionResizeMode(0, DHeaderView::Fixed);
        m_table->horizontalHeader()->setSectionResizeMode(1, DHeaderView::Stretch);
        m_table->horizontalHeader()->setSectionResizeMode(2, DHeaderView::Stretch);
        m_table->setColumnWidth(0, 32);
        m_table->setMinimumHeight(180);
        m_table->setMinimumWidth(480);
        applicationsLayout->addWidget(m_table);
        layout->addWidget(applicationsGroup, 1);
    }

    void load() override
    {
        m_persistent->setChecked(m_config->getBool(QStringLiteral("generalPersistent"), false));
        m_body->setChecked(m_config->getBool(QStringLiteral("generalIncludeBody"), true));
        m_icons->setChecked(m_config->getBool(QStringLiteral("generalSynchronizeIcons"), true));
        m_urgency->setValue(m_config->getInt(QStringLiteral("generalUrgency"), 0));

        m_applicationModel->clearApplications();
        const QVariantList list = m_config->getList(QStringLiteral("applications"));
        for (const QVariant &value : list) {
            const NotifyingApplication app = value.value<NotifyingApplication>();
            if (!m_applicationModel->containsApp(app.name))
                m_applicationModel->appendApp(app);
        }
        m_table->sortByColumn(1, Qt::AscendingOrder);
    }

    void save() override
    {
        m_config->set(QStringLiteral("generalPersistent"), m_persistent->isChecked());
        m_config->set(QStringLiteral("generalIncludeBody"), m_body->isChecked());
        m_config->set(QStringLiteral("generalSynchronizeIcons"), m_icons->isChecked());
        m_config->set(QStringLiteral("generalUrgency"), m_urgency->value());

        QVariantList list;
        const QVector<NotifyingApplication> apps = m_applicationModel->apps();
        list.reserve(apps.size());
        for (const NotifyingApplication &app : apps)
            list.append(QVariant::fromValue(app));
        m_config->setList(QStringLiteral("applications"), list);
    }

    void resetDefaults() override
    {
        m_persistent->setChecked(false);
        m_body->setChecked(true);
        m_icons->setChecked(true);
        m_urgency->setValue(0);
    }

private:
    DCheckBox *m_persistent = nullptr;
    DCheckBox *m_body = nullptr;
    DCheckBox *m_icons = nullptr;
    DSpinBox *m_urgency = nullptr;
    DTableView *m_table = nullptr;
    ApplicationListModel *m_applicationModel = nullptr;
};

PluginConfigPage *createPage(const QString &pluginId, KdeConnectPluginConfig *config, DWidget *parent)
{
    if (pluginId == kClipboardPlugin)
        return new ClipboardPage(config, parent);
    if (pluginId == kFindThisDevicePlugin)
        return new FindThisDevicePage(config, parent);
    if (pluginId == kPauseMusicPlugin)
        return new PauseMusicPage(config, parent);
    if (pluginId == kRunCommandPlugin)
        return new RunCommandPage(config, parent);
    if (pluginId == kSendNotificationsPlugin)
        return new SendNotificationsPage(config, parent);
    if (pluginId == kSharePlugin)
        return new SharePage(config, parent);
    return nullptr;
}
}

bool hasPluginConfig(const QString &pluginId)
{
    return isKnownConfigPlugin(pluginId);
}

bool openPluginConfigDialog(const QString &deviceId, const QString &pluginId, DWidget *parent)
{
    const QString id = normalizePluginId(pluginId);
    if (deviceId.isEmpty() || !isKnownConfigPlugin(id))
        return false;

    DDialog dialog(parent);
    dialog.setTitle(configDialogTitle(id));
    dialog.setIcon(parent ? parent->windowIcon() : QIcon());
    dialog.setOnButtonClickedClose(false);

    KdeConnectPluginConfig config(deviceId, id, &dialog);
    PluginConfigPage *page = createPage(id, &config, &dialog);
    if (!page)
        return false;
    page->setMinimumWidth(420);
    if (id == kRunCommandPlugin || id == kSendNotificationsPlugin)
        page->setMinimumWidth(560);
    dialog.addContent(page);
    page->load();

    const int cancelButton = dialog.addButton(QStringLiteral("取消"));
    const int defaultsButton = dialog.addButton(QStringLiteral("恢复默认"));
    const int okButton = dialog.addButton(QStringLiteral("确定"), true);

    QObject::connect(&dialog, &DDialog::buttonClicked, &dialog, [page, cancelButton, defaultsButton, okButton, &dialog](int index, const QString &) {
        if (index == cancelButton) {
            dialog.reject();
            return;
        }
        if (index == defaultsButton) {
            page->resetDefaults();
            return;
        }
        if (index == okButton) {
            page->save();
            dialog.accept();
        }
    });

    dialog.adjustSize();
    return dialog.exec() == DDialog::Accepted;
}
