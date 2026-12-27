// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#include "appcontroller.h"
#include "quick_selftest.h"
#include "quickbridge.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QFont>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QUrl>
#include <QtWebEngineQuick/qtwebenginequickglobal.h>

#include <cstdio>

int main(int argc, char *argv[])
{
    QtWebEngineQuick::initialize();
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("latex2html-quick"));
    QApplication::setOrganizationName(QStringLiteral("Cream-CN"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setStyle(QStringLiteral("Fusion"));
    QApplication::setFont(QFont(QStringLiteral("Noto Sans CJK SC"), 10));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("LaTeX 转 HTML（QtQuick 版）"));
    parser.addHelpOption();
    QCommandLineOption selfTestOpt(QStringLiteral("self-test"),
                                   QStringLiteral("运行一次无头界面与预览自检后退出"));
    QCommandLineOption screenshotOpt(QStringLiteral("screenshot"),
                                     QStringLiteral("自检截图保存路径"), QStringLiteral("path"),
                                     QStringLiteral("quick-ui.png"));
    parser.addOption(selfTestOpt);
    parser.addOption(screenshotOpt);
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("启动时打开的 .tex 文件"));
    parser.process(app);

    l2h::AppController controller;
    l2h::QuickBridge bridge(&controller);
    bridge.setSelfTest(parser.isSet(selfTestOpt));

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("appController"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("uiBridge"), &bridge);
    engine.load(QUrl(QStringLiteral("qrc:/quick/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        fprintf(stderr, "Main.qml 加载失败\n");
        return 1;
    }

    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window) {
        fprintf(stderr, "根对象不是 QQuickWindow\n");
        return 1;
    }
    window->resize(1440, 900);
    window->show();

    if (parser.isSet(selfTestOpt)) {
        auto *selfTest = new l2h::QuickSelfTest(window, &controller, &bridge,
                                                parser.value(screenshotOpt), &engine);
        QTimer::singleShot(0, selfTest, &l2h::QuickSelfTest::start);
    } else if (!parser.positionalArguments().isEmpty()) {
        const QString file = parser.positionalArguments().first();
        if (QFileInfo::exists(file)) {
            const QString err = controller.openFilePath(file);
            if (!err.isEmpty()) {
                bridge.setSelfTest(false);
                controller.setMessage(err, false);
            }
        }
    }

    return app.exec();
}
