// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#include "mainwindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QFont>
#include <QStyle>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("latex2html-widgets"));
    QApplication::setOrganizationName(QStringLiteral("Cream-CN"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setStyle(QStringLiteral("Fusion"));
    QApplication::setFont(QFont(QStringLiteral("Noto Sans CJK SC"), 10));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("LaTeX 转 HTML（QtWidgets 版）"));
    parser.addHelpOption();
    QCommandLineOption selfTestOpt(QStringLiteral("self-test"),
                                   QStringLiteral("运行一次无头界面与预览自检后退出"));
    QCommandLineOption screenshotOpt(QStringLiteral("screenshot"),
                                     QStringLiteral("自检截图保存路径"), QStringLiteral("path"),
                                     QStringLiteral("widgets-ui.png"));
    parser.addOption(selfTestOpt);
    parser.addOption(screenshotOpt);
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("启动时打开的 .tex 文件"));
    parser.process(app);

    MainWindow window;
    window.show();

    if (parser.isSet(selfTestOpt)) {
        window.startSelfTest(parser.value(screenshotOpt));
    } else if (!parser.positionalArguments().isEmpty()) {
        const QString file = parser.positionalArguments().first();
        if (QFileInfo::exists(file)) {
            window.openInitialFile(file);
        }
    }

    return app.exec();
}
