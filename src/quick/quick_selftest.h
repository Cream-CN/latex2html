// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QObject>
#include <QString>

class QWindow;

namespace l2h {

class AppController;
class QuickBridge;

// 无头自检器：验证 QML 控件、公式 SVG、缩放、查找、日志页和单文件导出并截图。
class QuickSelfTest : public QObject
{
    Q_OBJECT
public:
    QuickSelfTest(QWindow *window, AppController *controller, QuickBridge *bridge,
                  const QString &screenshotPath, QObject *parent = nullptr);
    void start();

private:
    QWindow *m_window;
    AppController *m_controller;
    QuickBridge *m_bridge;
    QString m_screenshotPath;
};

} // namespace l2h
