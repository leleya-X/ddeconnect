/*
 * SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <DWidget>

#include <QString>

namespace PluginControlDialogs {

void openMultimediaControl(const QString &deviceId, Dtk::Widget::DWidget *parent);
void openNotifications(const QString &deviceId, Dtk::Widget::DWidget *parent);
void openRemoteInput(const QString &deviceId, Dtk::Widget::DWidget *parent);
void openRunCommands(const QString &deviceId, Dtk::Widget::DWidget *parent);
void openPresentationRemote(const QString &deviceId, Dtk::Widget::DWidget *parent);
void openVolumeControl(const QString &deviceId, Dtk::Widget::DWidget *parent);

}
