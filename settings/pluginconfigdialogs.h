/*
 * SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include <QString>

#include <DWidget>

bool hasPluginConfig(const QString &pluginId);
bool openPluginConfigDialog(const QString &deviceId, const QString &pluginId, Dtk::Widget::DWidget *parent);
