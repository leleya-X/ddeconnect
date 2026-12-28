/*
 * SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "plugincontrolsdialogs.h"

#include "interfaces/dbusinterfaces.h"
#include "interfaces/notificationsmodel.h"
#include "interfaces/remotecommandsmodel.h"
#include "interfaces/remotesinksmodel.h"

#include <DComboBox>
#include <DDialog>
#include <DFontSizeManager>
#include <DFrame>
#include <DIconTheme>
#include <dinputdialog.h>
#include <DLabel>
#include <DListView>
#include <DPalette>
#include <DPushButton>
#include <DScrollArea>
#include <DSlider>
#include <DStandardItem>
#include <DTextEdit>
#include <DToolButton>
#include <DWidget>

#include <QAction>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMouseEvent>
#include <QObject>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>

DWIDGET_USE_NAMESPACE

namespace
{

constexpr int kControlButtonIconSize = 22;

void prepareDialog(DDialog &dialog, const QString &title)
{
    dialog.setWindowTitle(title);
    dialog.setTitle(title);
    dialog.setOnButtonClickedClose(true);
    dialog.addButton(QStringLiteral("关闭"), true, DDialog::ButtonRecommend);
}

DToolButton *makeIconToolButton(const QString &tooltip, const QString &iconName, QWidget *parent)
{
    auto *button = new DToolButton(parent);
    button->setToolTip(tooltip);
    button->setAccessibleName(tooltip);
    button->setIcon(DIconTheme::findQIcon(iconName));
    button->setIconSize(QSize(kControlButtonIconSize, kControlButtonIconSize));
    button->setAutoRaise(true);
    button->setToolButtonStyle(Qt::ToolButtonIconOnly);
    return button;
}

QString formatDuration(qint64 milliseconds)
{
    const qint64 totalSeconds = qMax<qint64>(0, milliseconds) / 1000;
    const qint64 hours = totalSeconds / 3600;
    const qint64 minutes = (totalSeconds % 3600) / 60;
    const qint64 seconds = totalSeconds % 60;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours, 2, 10, QLatin1Char('0'))
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(seconds, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'));
}

class TouchpadWidget : public DWidget
{
public:
    explicit TouchpadWidget(RemoteControlDbusInterface *control, QWidget *parent = nullptr)
        : DWidget(parent)
        , m_control(control)
    {
        setMouseTracking(true);
        setCursor(Qt::BlankCursor);
        setFocusPolicy(Qt::StrongFocus);
        setMinimumHeight(220);
    }

protected:
    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (m_lastPos.x() >= 0) {
            const QPoint delta = event->pos() - m_lastPos;
            if (!delta.isNull()) {
                m_control->moveCursor(delta);
                if (event->buttons() & Qt::LeftButton)
                    m_moved = true;
            }
        }
        m_lastPos = event->pos();
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        setFocus();
        m_lastPos = event->pos();
        m_pressedPos = event->pos();
        m_moved = false;
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        const bool isClick = !m_moved && (m_pressedPos - event->pos()).manhattanLength() < 4;
        QVariantMap command;
        if (isClick) {
            if (event->button() == Qt::LeftButton)
                command.insert(QStringLiteral("singleclick"), true);
            else if (event->button() == Qt::RightButton)
                command.insert(QStringLiteral("rightclick"), true);
            else if (event->button() == Qt::MiddleButton)
                command.insert(QStringLiteral("middleclick"), true);
        }
        if (!command.isEmpty())
            m_control->sendCommand(command);

        QVariantMap release;
        release.insert(QStringLiteral("singlerelease"), true);
        m_control->sendCommand(release);
        m_lastPos = QPoint(-1, -1);
    }

    void wheelEvent(QWheelEvent *event) override
    {
        QVariantMap command;
        command.insert(QStringLiteral("scroll"), true);
        command.insert(QStringLiteral("dx"), event->angleDelta().x());
        command.insert(QStringLiteral("dy"), event->angleDelta().y());
        m_control->sendCommand(command);
        event->accept();
    }

private:
    RemoteControlDbusInterface *m_control = nullptr;
    QPoint m_lastPos = QPoint(-1, -1);
    QPoint m_pressedPos;
    bool m_moved = false;
};

class RemoteKeyEdit : public DTextEdit
{
public:
    explicit RemoteKeyEdit(RemoteKeyboardDbusInterface *keyboard, QWidget *parent = nullptr)
        : DTextEdit(parent)
        , m_keyboard(keyboard)
    {
        setAcceptRichText(false);
        setMinimumHeight(86);
        setFocusPolicy(Qt::StrongFocus);
    }

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        QVariantMap keyEvent;
        keyEvent.insert(QStringLiteral("key"), event->key());
        keyEvent.insert(QStringLiteral("modifiers"), int(event->modifiers()));
        keyEvent.insert(QStringLiteral("text"), event->text());
        m_keyboard->sendQKeyEvent(keyEvent, true);
        event->accept();
    }

private:
    RemoteKeyboardDbusInterface *m_keyboard = nullptr;
};

}

namespace PluginControlDialogs
{

void openMultimediaControl(const QString &deviceId, Dtk::Widget::DWidget *parent)
{
    DDialog dialog(parent);
    prepareDialog(dialog, QStringLiteral("多媒体控制"));

    auto *page = new DWidget(&dialog);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    auto *mpris = new MprisDbusInterface(deviceId, &dialog);
    int volumeUnmuted = qMax(1, mpris->volume());

    auto *playerCombo = new DComboBox(page);
    layout->addWidget(playerCombo);

    auto *titleLabel = new DLabel(page);
    titleLabel->setTextFormat(Qt::PlainText);
    titleLabel->setWordWrap(true);
    DFontSizeManager::instance()->bind(titleLabel, DFontSizeManager::T6, QFont::Bold);
    layout->addWidget(titleLabel);

    auto *artistLabel = new DLabel(page);
    artistLabel->setTextFormat(Qt::PlainText);
    artistLabel->setWordWrap(true);
    layout->addWidget(artistLabel);

    auto *albumLabel = new DLabel(page);
    albumLabel->setTextFormat(Qt::PlainText);
    albumLabel->setWordWrap(true);
    layout->addWidget(albumLabel);

    auto *buttonsRow = new QHBoxLayout;
    buttonsRow->setSpacing(12);
    auto *previousButton = makeIconToolButton(QStringLiteral("上一首"), QStringLiteral("media-skip-backward"), page);
    auto *playButton = makeIconToolButton(QStringLiteral("播放/暂停"), QStringLiteral("media-playback-start"), page);
    auto *nextButton = makeIconToolButton(QStringLiteral("下一首"), QStringLiteral("media-skip-forward"), page);
    buttonsRow->addStretch();
    buttonsRow->addWidget(previousButton);
    buttonsRow->addWidget(playButton);
    buttonsRow->addWidget(nextButton);
    buttonsRow->addStretch();
    layout->addLayout(buttonsRow);

    auto *positionRow = new QHBoxLayout;
    auto *positionLabel = new DLabel(page);
    auto *positionSlider = new DSlider(Qt::Horizontal, page);
    positionSlider->setMinimum(0);
    positionSlider->setMaximum(1);
    auto *lengthLabel = new DLabel(page);
    positionRow->addWidget(positionLabel);
    positionRow->addWidget(positionSlider, 1);
    positionRow->addWidget(lengthLabel);
    layout->addLayout(positionRow);

    auto *volumeRow = new QHBoxLayout;
    auto *muteButton = makeIconToolButton(QStringLiteral("静音"), QStringLiteral("audio-volume-high"), page);
    auto *volumeSlider = new DSlider(Qt::Horizontal, page);
    volumeSlider->setMinimum(0);
    volumeSlider->setMaximum(100);
    volumeRow->addWidget(muteButton);
    volumeRow->addWidget(volumeSlider, 1);
    layout->addLayout(volumeRow);

    auto updateUi = [&]() {
        {
            QSignalBlocker blocker(playerCombo);
            const QStringList players = mpris->playerList();
            QStringList currentPlayers;
            for (int i = 0; i < playerCombo->count(); ++i)
                currentPlayers.append(playerCombo->itemText(i));
            if (currentPlayers != players) {
                playerCombo->clear();
                playerCombo->addItems(players);
            }
            const QString player = mpris->player();
            if (!player.isEmpty() && playerCombo->currentText() != player)
                playerCombo->setCurrentText(player);
        }

        titleLabel->setText(mpris->title());
        artistLabel->setText(mpris->artist());
        albumLabel->setText(mpris->album());
        artistLabel->setVisible(!mpris->artist().isEmpty());
        albumLabel->setVisible(!mpris->album().isEmpty());

        playButton->setIcon(DIconTheme::findQIcon(mpris->isPlaying()
                                                     ? QStringLiteral("media-playback-pause")
                                                     : QStringLiteral("media-playback-start")));
        positionSlider->setEnabled(mpris->canSeek());
        positionSlider->setMaximum(qMax(1, mpris->length()));
        if (!positionSlider->slider()->isSliderDown())
            positionSlider->setValue(qBound(0, mpris->position(), positionSlider->maximum()));
        positionLabel->setText(formatDuration(positionSlider->value()));
        lengthLabel->setText(formatDuration(mpris->length()));

        {
            QSignalBlocker blocker(volumeSlider);
            if (mpris->volume() > 0)
                volumeUnmuted = mpris->volume();
            volumeSlider->setValue(qBound(0, mpris->volume(), 100));
        }
        const bool muted = mpris->volume() == 0;
        muteButton->setIcon(DIconTheme::findQIcon(muted ? QStringLiteral("audio-volume-muted")
                                                        : QStringLiteral("audio-volume-high")));
        muteButton->setToolTip(muted ? QStringLiteral("取消静音") : QStringLiteral("静音"));
    };

    QObject::connect(previousButton, &DToolButton::clicked, &dialog, [=]() {
        mpris->sendAction(QStringLiteral("Previous"));
    });
    QObject::connect(playButton, &DToolButton::clicked, &dialog, [=]() {
        mpris->sendAction(QStringLiteral("PlayPause"));
    });
    QObject::connect(nextButton, &DToolButton::clicked, &dialog, [=]() {
        mpris->sendAction(QStringLiteral("Next"));
    });
    QObject::connect(playerCombo, &DComboBox::currentTextChanged, &dialog, [=](const QString &player) {
        if (!player.isEmpty() && mpris->player() != player)
            mpris->setPlayer(player);
    });
    QObject::connect(positionSlider, &DSlider::sliderReleased, &dialog, [=]() {
        if (mpris->canSeek())
            mpris->setPosition(positionSlider->value());
    });
    QObject::connect(volumeSlider, &DSlider::valueChanged, &dialog, [=](int value) {
        if (mpris->volume() != value)
            mpris->setVolume(value);
    });
    QObject::connect(muteButton, &DToolButton::clicked, &dialog, [=]() {
        if (mpris->volume() == 0)
            mpris->setVolume(qBound(1, volumeUnmuted, 100));
        else
            mpris->setVolume(0);
    });
    QObject::connect(mpris, &MprisDbusInterface::propertiesChangedProxy, &dialog, updateUi);

    auto *timer = new QTimer(&dialog);
    timer->setInterval(1000);
    QObject::connect(timer, &QTimer::timeout, &dialog, updateUi);
    timer->start();

    mpris->requestPlayerList();
    updateUi();

    page->setMinimumWidth(460);
    dialog.addContent(page);
    dialog.exec();
}

void openNotifications(const QString &deviceId, Dtk::Widget::DWidget *parent)
{
    DDialog dialog(parent);
    prepareDialog(dialog, QStringLiteral("通知"));

    auto *page = new DWidget(&dialog);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto *model = new NotificationsModel(&dialog);
    auto *listModel = new QStandardItemModel(&dialog);
    auto *dismissAllButton = new DPushButton(QStringLiteral("全部关闭"), page);
    layout->addWidget(dismissAllButton);

    auto *emptyLabel = new DLabel(QStringLiteral("没有通知"), page);
    emptyLabel->setTextFormat(Qt::PlainText);
    emptyLabel->setForegroundRole(DPalette::TextTips);
    layout->addWidget(emptyLabel);

    auto *list = new DListView(page);
    list->setModel(listModel);
    list->setSelectionMode(DListView::NoSelection);
    list->setEditTriggers(DListView::NoEditTriggers);
    list->setFrameShape(DFrame::NoFrame);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setItemSpacing(1);
    list->setMinimumHeight(320);
    layout->addWidget(list, 1);

    auto rebuild = [&]() {
        listModel->clear();
        for (int row = 0; row < model->rowCount(); ++row) {
            const QModelIndex index = model->index(row, 0);
            const QString appName = model->data(index, NotificationsModel::AppNameModelRole).toString();
            const QString title = model->data(index, NotificationsModel::TitleModelRole).toString();
            const QString text = model->data(index, NotificationsModel::TextModelRole).toString();
            const QIcon icon = model->data(index, NotificationsModel::IconModelRole).value<QIcon>();
            NotificationDbusInterface *notification = model->getNotification(index);

            auto *item = new DStandardItem(icon, title.isEmpty() ? appName : title);
            QString description = appName;
            if (!text.isEmpty())
                description += QStringLiteral(" — ") + text;
            if (!description.isEmpty()) {
                auto *descriptionAction = new DViewItemAction;
                descriptionAction->setText(description);
                descriptionAction->setFontSize(DFontSizeManager::T8);
                descriptionAction->setTextColorRole(DPalette::TextTips);
                item->setTextActionList({descriptionAction});
            }

            if (notification) {
                QList<DViewItemAction *> actions;
                if (notification->dismissable()) {
                    auto *dismissAction = new DViewItemAction(Qt::AlignVCenter, QSize(), QSize(), true);
                    dismissAction->setText(QStringLiteral("关闭"));
                    dismissAction->setFontSize(DFontSizeManager::T8);
                    dismissAction->setTextColorRole(DPalette::TextLively);
                    QObject::connect(dismissAction, &QAction::triggered, &dialog, [notification]() {
                        notification->dismiss();
                    });
                    actions.append(dismissAction);
                }
                if (!notification->replyId().isEmpty()) {
                    auto *replyAction = new DViewItemAction(Qt::AlignVCenter, QSize(), QSize(), true);
                    replyAction->setText(QStringLiteral("回复"));
                    replyAction->setFontSize(DFontSizeManager::T8);
                    replyAction->setTextColorRole(DPalette::TextLively);
                    QObject::connect(replyAction, &QAction::triggered, &dialog, [&dialog, notification, appName]() {
                        bool ok = false;
                        const QString reply = Dtk::Widget::DInputDialog::getText(&dialog,
                                                                    QStringLiteral("回复通知"),
                                                                    QStringLiteral("回复 %1").arg(appName),
                                                                    QLineEdit::Normal,
                                                                    QString(),
                                                                    &ok);
                        if (ok && !reply.isEmpty())
                            notification->sendReply(reply);
                    });
                    actions.append(replyAction);
                }
                if (!actions.isEmpty())
                    item->setActionList(Qt::RightEdge, actions);
            }
            listModel->appendRow(item);
        }
        const bool empty = listModel->rowCount() == 0;
        emptyLabel->setVisible(empty);
        list->setVisible(!empty);
        dismissAllButton->setEnabled(model->isAnyDimissable());
    };

    QObject::connect(dismissAllButton, &DPushButton::clicked, &dialog, [model]() {
        model->dismissAll();
    });
    QObject::connect(model, &QAbstractItemModel::rowsInserted, &dialog, rebuild);
    QObject::connect(model, &QAbstractItemModel::rowsRemoved, &dialog, rebuild);
    QObject::connect(model, &QAbstractItemModel::modelReset, &dialog, rebuild);
    QObject::connect(model, &QAbstractItemModel::dataChanged, &dialog, rebuild);
    model->setDeviceId(deviceId);
    rebuild();

    page->setMinimumWidth(520);
    page->setMinimumHeight(360);
    dialog.addContent(page);
    dialog.exec();
}

void openRemoteInput(const QString &deviceId, Dtk::Widget::DWidget *parent)
{
    DDialog dialog(parent);
    prepareDialog(dialog, QStringLiteral("远程输入"));

    auto *page = new DWidget(&dialog);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto *control = new RemoteControlDbusInterface(deviceId, &dialog);
    auto *keyboard = new RemoteKeyboardDbusInterface(deviceId, &dialog);

    auto *touchLabel = new DLabel(QStringLiteral("触摸板"), page);
    touchLabel->setTextFormat(Qt::PlainText);
    layout->addWidget(touchLabel);

    auto *touchFrame = new DFrame(page);
    touchFrame->setFrameShape(DFrame::Box);
    touchFrame->setLineWidth(1);
    auto *touchLayout = new QVBoxLayout(touchFrame);
    touchLayout->setContentsMargins(1, 1, 1, 1);
    auto *touchpad = new TouchpadWidget(control, touchFrame);
    touchLayout->addWidget(touchpad);
    layout->addWidget(touchFrame, 1);

    auto *buttonsRow = new QHBoxLayout;
    auto *leftButton = new DPushButton(QStringLiteral("左键"), page);
    auto *middleButton = new DPushButton(QStringLiteral("中键"), page);
    auto *rightButton = new DPushButton(QStringLiteral("右键"), page);
    buttonsRow->addWidget(leftButton);
    buttonsRow->addWidget(middleButton);
    buttonsRow->addWidget(rightButton);
    layout->addLayout(buttonsRow);

    QObject::connect(leftButton, &DPushButton::clicked, &dialog, [control]() {
        control->sendCommand(QVariantMap{{QStringLiteral("singleclick"), true}});
    });
    QObject::connect(middleButton, &DPushButton::clicked, &dialog, [control]() {
        control->sendCommand(QVariantMap{{QStringLiteral("middleclick"), true}});
    });
    QObject::connect(rightButton, &DPushButton::clicked, &dialog, [control]() {
        control->sendCommand(QVariantMap{{QStringLiteral("rightclick"), true}});
    });

    auto *keyLabel = new DLabel(page);
    keyLabel->setTextFormat(Qt::PlainText);
    keyLabel->setWordWrap(true);
    layout->addWidget(keyLabel);

    auto *keyEdit = new RemoteKeyEdit(keyboard, page);
    layout->addWidget(keyEdit);

    auto updateKeyboardState = [=]() {
        const bool available = keyboard->remoteState();
        keyEdit->setEnabled(available);
        keyLabel->setText(available
                              ? QStringLiteral("无线键盘已连接：点击下方区域后可直接输入按键。")
                              : QStringLiteral("设备的远程键盘未启用。请先在设备上启用远程输入。"));
    };
    QObject::connect(keyboard, &RemoteKeyboardDbusInterface::remoteStateChangedProxy, &dialog, updateKeyboardState);
    updateKeyboardState();

    page->setMinimumWidth(500);
    dialog.addContent(page);
    dialog.exec();
}

void openRunCommands(const QString &deviceId, Dtk::Widget::DWidget *parent)
{
    DDialog dialog(parent);
    prepareDialog(dialog, QStringLiteral("运行命令"));

    auto *page = new DWidget(&dialog);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto *interface = new RemoteCommandsDbusInterface(deviceId, &dialog);
    auto *commands = new RemoteCommandsModel(&dialog);
    auto *listModel = new QStandardItemModel(&dialog);

    auto *editButton = new DPushButton(QStringLiteral("在设备上编辑命令"), page);
    layout->addWidget(editButton);

    auto *emptyLabel = new DLabel(QStringLiteral("设备上没有定义远程命令"), page);
    emptyLabel->setTextFormat(Qt::PlainText);
    emptyLabel->setForegroundRole(DPalette::TextTips);
    layout->addWidget(emptyLabel);

    auto *list = new DListView(page);
    list->setModel(listModel);
    list->setSelectionMode(DListView::NoSelection);
    list->setEditTriggers(DListView::NoEditTriggers);
    list->setFrameShape(DFrame::NoFrame);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setItemSpacing(1);
    list->setMinimumHeight(280);
    layout->addWidget(list, 1);

    auto rebuild = [=]() {
        listModel->clear();
        for (int row = 0; row < commands->rowCount(); ++row) {
            const QModelIndex index = commands->index(row, 0);
            const QString key = commands->data(index, RemoteCommandsModel::KeyRole).toString();
            const QString name = commands->data(index, RemoteCommandsModel::NameRole).toString();
            const QString command = commands->data(index, RemoteCommandsModel::CommandRole).toString();
            auto *item = new DStandardItem(DIconTheme::findQIcon(QStringLiteral("system-run")), name);
            item->setData(key, Qt::UserRole);
            if (!command.isEmpty()) {
                auto *descriptionAction = new DViewItemAction;
                descriptionAction->setText(command);
                descriptionAction->setFontSize(DFontSizeManager::T8);
                descriptionAction->setTextColorRole(DPalette::TextTips);
                item->setTextActionList({descriptionAction});
            }
            listModel->appendRow(item);
        }
        const bool empty = listModel->rowCount() == 0;
        emptyLabel->setVisible(empty);
        list->setVisible(!empty);
    };

    QObject::connect(editButton, &DPushButton::clicked, &dialog, [interface]() {
        interface->editCommands();
    });
    QObject::connect(list, &DListView::clicked, &dialog, [interface](const QModelIndex &index) {
        const QString key = index.data(Qt::UserRole).toString();
        if (!key.isEmpty())
            interface->triggerCommand(key);
    });
    QObject::connect(commands, &QAbstractItemModel::rowsInserted, &dialog, rebuild);
    QObject::connect(commands, &QAbstractItemModel::rowsRemoved, &dialog, rebuild);
    QObject::connect(commands, &QAbstractItemModel::modelReset, &dialog, rebuild);
    QObject::connect(commands, &QAbstractItemModel::dataChanged, &dialog, rebuild);
    commands->setDeviceId(deviceId);
    rebuild();

    page->setMinimumWidth(480);
    page->setMinimumHeight(320);
    dialog.addContent(page);
    dialog.exec();
}

void openPresentationRemote(const QString &deviceId, Dtk::Widget::DWidget *parent)
{
    DDialog dialog(parent);
    prepareDialog(dialog, QStringLiteral("演示遥控"));

    auto *page = new DWidget(&dialog);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto *keyboard = new RemoteKeyboardDbusInterface(deviceId, &dialog);

    auto *label = new DLabel(QStringLiteral("控制正在演示的设备"), page);
    label->setTextFormat(Qt::PlainText);
    layout->addWidget(label);

    auto *buttonsRow = new QHBoxLayout;
    auto *previousButton = new DPushButton(QStringLiteral("上一页"), page);
    auto *nextButton = new DPushButton(QStringLiteral("下一页"), page);
    auto *fullScreenButton = new DPushButton(QStringLiteral("全屏 (F5)"), page);
    buttonsRow->addWidget(previousButton);
    buttonsRow->addWidget(nextButton);
    buttonsRow->addWidget(fullScreenButton);
    layout->addLayout(buttonsRow);
    layout->addStretch();

    QObject::connect(previousButton, &DPushButton::clicked, &dialog, [keyboard]() {
        keyboard->sendKeyPress(QStringLiteral("p"));
    });
    QObject::connect(nextButton, &DPushButton::clicked, &dialog, [keyboard]() {
        keyboard->sendKeyPress(QStringLiteral("n"));
    });
    QObject::connect(fullScreenButton, &DPushButton::clicked, &dialog, [keyboard]() {
        keyboard->sendKeyPress(QString(), 25);
    });

    page->setMinimumWidth(420);
    dialog.addContent(page);
    dialog.exec();
}

class VolumeControlPage : public DWidget
{
public:
    explicit VolumeControlPage(RemoteSinksModel *model, QWidget *parent = nullptr)
        : DWidget(parent)
        , m_model(model)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);

        m_scroll = new DScrollArea(this);
        m_scroll->setWidgetResizable(true);
        m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_scroll->setFrameShape(DFrame::NoFrame);
        layout->addWidget(m_scroll);

        m_content = new DWidget;
        m_contentLayout = new QVBoxLayout(m_content);
        m_contentLayout->setContentsMargins(0, 0, 0, 0);
        m_contentLayout->setSpacing(12);
        m_scroll->setWidget(m_content);

        QObject::connect(m_model, &QAbstractItemModel::modelReset, this, [this]() {
            rebuild();
        });
        QObject::connect(m_model, &QAbstractItemModel::rowsInserted, this, [this]() {
            rebuild();
        });
        QObject::connect(m_model, &QAbstractItemModel::rowsRemoved, this, [this]() {
            rebuild();
        });
        QObject::connect(m_model, &QAbstractItemModel::dataChanged, this, [this]() {
            updateRows();
        });
    }

    void rebuild()
    {
        while (QLayoutItem *item = m_contentLayout->takeAt(0)) {
            if (item->widget())
                item->widget()->deleteLater();
            delete item;
        }
        m_rows.clear();

        if (m_model->rowCount() == 0) {
            auto *empty = new DLabel(QStringLiteral("未发现可控制的音频设备"), m_content);
            empty->setTextFormat(Qt::PlainText);
            empty->setForegroundRole(DPalette::TextTips);
            m_contentLayout->addWidget(empty);
            return;
        }

        for (int row = 0; row < m_model->rowCount(); ++row) {
            const QModelIndex index = m_model->index(row, 0);
            const int maxVolume = m_model->data(index, RemoteSinksModel::MaxVolumeRole).toInt();

            auto *rowWidget = new DWidget(m_content);
            auto *rowLayout = new QVBoxLayout(rowWidget);
            rowLayout->setContentsMargins(0, 0, 0, 0);
            rowLayout->setSpacing(4);

            auto *label = new DLabel(m_model->data(index, RemoteSinksModel::DescriptionRole).toString(), rowWidget);
            label->setTextFormat(Qt::PlainText);
            rowLayout->addWidget(label);

            auto *controlsLayout = new QHBoxLayout;
            auto *muteButton = makeIconToolButton(QStringLiteral("静音"), QStringLiteral("audio-volume-high"), rowWidget);
            auto *slider = new DSlider(Qt::Horizontal, rowWidget);
            slider->setMinimum(0);
            slider->setMaximum(qMax(1, maxVolume));
            controlsLayout->addWidget(muteButton);
            controlsLayout->addWidget(slider, 1);
            rowLayout->addLayout(controlsLayout);

            m_contentLayout->addWidget(rowWidget);

            Row rowState;
            rowState.slider = slider;
            rowState.muteButton = muteButton;
            m_rows.append(rowState);

            QObject::connect(slider, &DSlider::valueChanged, this, [this, row](int value) {
                if (m_suppressUpdates)
                    return;
                m_model->setData(m_model->index(row, 0), value, RemoteSinksModel::VolumeRole);
            });
            QObject::connect(muteButton, &DToolButton::clicked, this, [this, row]() {
                const QModelIndex index = m_model->index(row, 0);
                m_model->setData(index, !m_model->data(index, RemoteSinksModel::MutedRole).toBool(),
                                 RemoteSinksModel::MutedRole);
            });
        }
        updateRows();
    }

    void updateRows()
    {
        m_suppressUpdates = true;
        for (int row = 0; row < m_rows.size() && row < m_model->rowCount(); ++row) {
            const QModelIndex index = m_model->index(row, 0);
            Row &state = m_rows[row];
            {
                QSignalBlocker blocker(state.slider);
                state.slider->setValue(m_model->data(index, RemoteSinksModel::VolumeRole).toInt());
            }
            const bool muted = m_model->data(index, RemoteSinksModel::MutedRole).toBool();
            state.muteButton->setIcon(DIconTheme::findQIcon(muted ? QStringLiteral("audio-volume-muted")
                                                                  : QStringLiteral("audio-volume-high")));
            state.muteButton->setToolTip(muted ? QStringLiteral("取消静音") : QStringLiteral("静音"));
        }
        m_suppressUpdates = false;
    }

private:
    struct Row {
        DSlider *slider = nullptr;
        DToolButton *muteButton = nullptr;
    };

    RemoteSinksModel *m_model = nullptr;
    DScrollArea *m_scroll = nullptr;
    DWidget *m_content = nullptr;
    QVBoxLayout *m_contentLayout = nullptr;
    QVector<Row> m_rows;
    bool m_suppressUpdates = false;
};

void openVolumeControl(const QString &deviceId, Dtk::Widget::DWidget *parent)
{
    DDialog dialog(parent);
    prepareDialog(dialog, QStringLiteral("音量控制"));

    auto *model = new RemoteSinksModel(&dialog);
    auto *page = new DWidget(&dialog);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *volumePage = new VolumeControlPage(model, page);
    layout->addWidget(volumePage);
    page->setMinimumWidth(460);
    page->setMinimumHeight(340);

    model->setDeviceId(deviceId);
    volumePage->rebuild();

    dialog.addContent(page);
    dialog.exec();
}

}
