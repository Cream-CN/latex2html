// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#include "appcontroller.h"
#include "backendcatalog.h"
#include "html_packager.h"
#include "preview_server.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTcpSocket>
#include <QUuid>
#include <QtTest>

using namespace l2h;

class TestCore : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        qputenv("XDG_CONFIG_HOME", QByteArray(QDir::temp().filePath("l2h-test-config").toUtf8()));
    }

    void commandLineParsing()
    {
        QString err;
        const QStringList parts = BackendCatalog::splitCommandLine(
            QStringLiteral("pandoc \"{input}\" -s -o '{output}' --metadata=title:\"My Doc\""), &err);
        QCOMPARE(err, QString());
        QCOMPARE(parts.size(), 6);
        QCOMPARE(parts.at(1), QStringLiteral("{input}"));

        const QStringList bad = BackendCatalog::splitCommandLine(
            QStringLiteral("pandoc \"unclosed"), &err);
        QVERIFY(bad.isEmpty());
        QVERIFY(!err.isEmpty());
    }

    void backendCommandSpecs()
    {
        ConversionOptions opts;
        opts.engineIndex = PandocEngine;
        opts.mathIndex = LocalMathJax;
        QString err;
        const CommandSpec p = BackendCatalog::buildCommand(
            opts, QStringLiteral("/tmp/a b/in.tex"), QStringLiteral("/tmp/out/p.html"),
            QStringLiteral("/tmp/out"), QStringLiteral("/tmp/a b"), &err);
        QCOMPARE(err, QString());
        QVERIFY(p.arguments.contains(QStringLiteral("--mathjax=mathjax/tex-svg.js")));
        QCOMPARE(p.expectedHtmlFile, QStringLiteral("/tmp/out/p.html"));

        opts.engineIndex = Tex4htEngine;
        const CommandSpec t = BackendCatalog::buildCommand(
            opts, QStringLiteral("/tmp/work/input.tex"), QStringLiteral("/tmp/work/preview.html"),
            QStringLiteral("/tmp/work"), QString(), &err);
        QCOMPARE(t.expectedHtmlFile, QStringLiteral("/tmp/work/input.html"));
        QVERIFY(t.arguments.contains(QStringLiteral("xhtml,svg,charset=utf-8")));

        opts.engineIndex = CustomEngine;
        opts.customCommand = QStringLiteral("mytool --in {input} --out {output}");
        const CommandSpec c = BackendCatalog::buildCommand(
            opts, QStringLiteral("/tmp/in.tex"), QStringLiteral("/tmp/out.html"),
            QStringLiteral("/tmp"), QString(), &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(c.arguments, QStringList({QStringLiteral("--in"), QStringLiteral("/tmp/in.tex"),
                                           QStringLiteral("--out"), QStringLiteral("/tmp/out.html")}));
    }

    void packagerSingleFileAndFolder()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString pngBase64 = QStringLiteral("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO7Z0ioAAAAASUVORK5CYII=");
        QFile png(dir.filePath("dot.png"));
        QVERIFY(png.open(QIODevice::WriteOnly));
        png.write(QByteArray::fromBase64(pngBase64.toLatin1()));
        png.close();

        QFile css(dir.filePath("style.css"));
        QVERIFY(css.open(QIODevice::WriteOnly));
        css.write("body { color: #123456; }");
        css.close();

        QDir().mkpath(dir.filePath("mathjax"));
        QFile js2(dir.filePath("mathjax/tex-svg.js"));
        QVERIFY(js2.open(QIODevice::WriteOnly));
        js2.write("window.__testMath = 42;");
        js2.close();

        QFile html(dir.filePath("preview.html"));
        QVERIFY(html.open(QIODevice::WriteOnly));
        html.write("<html><head><link rel=\"stylesheet\" href=\"style.css\"></head>"
                   "<body><img src=\"dot.png\"><script src=\"mathjax/tex-svg.js\" type=\"text/javascript\"></script>"
                   "</body></html>");
        html.close();

        const QString singlePath = dir.filePath("out/single.html");
        QDir().mkpath(dir.filePath("out"));
        QString err;
        QVERIFY2(HtmlPackager::exportHtml(dir.filePath("preview.html"), singlePath, true, &err),
                 qPrintable(err));
        QFile single(singlePath);
        QVERIFY(single.open(QIODevice::ReadOnly));
        const QString packed = QString::fromUtf8(single.readAll());
        QVERIFY(packed.contains("window.__testMath = 42"));
        QVERIFY(packed.contains("#123456"));
        QVERIFY(packed.contains("data:image/png;base64,"));
        QVERIFY(!packed.contains("src=\"mathjax/tex-svg.js\""));

        const QString folderPath = dir.filePath("out/folder.html");
        QVERIFY2(HtmlPackager::exportHtml(dir.filePath("preview.html"), folderPath, false, &err),
                 qPrintable(err));
        QVERIFY(QFileInfo::exists(dir.filePath("out/folder_files/style.css")));
        QVERIFY(QFileInfo::exists(dir.filePath("out/folder_files/mathjax/tex-svg.js")));
        QFile folder(folderPath);
        QVERIFY(folder.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(folder.readAll()).contains("folder_files/style.css"));
    }

    void pandocEndToEndConversionAndExport()
    {
        if (BackendCatalog::executableForEngine(PandocEngine).isEmpty()) {
            QSKIP("pandoc is not installed");
        }
        AppController controller;
        controller.setAutoPreview(false);
        controller.setEngineIndex(PandocEngine);
        controller.setMathIndex(LocalMathJax);
        controller.setSourceText(AppController::sampleSource());
        QVERIFY(!controller.sourceText().isEmpty());

        QElapsedTimer timer;
        timer.start();
        QMetaObject::invokeMethod(&controller, "convertNow", Qt::QueuedConnection);
        QElapsedTimer waitTimer;
        waitTimer.start();
        while (controller.lastHtmlPath().isEmpty() && controller.busy()) {
            QTest::qWait(50);
        }
        QTRY_VERIFY_WITH_TIMEOUT(!controller.lastHtmlPath().isEmpty(), 30000);
        QVERIFY2(timer.elapsed() < 30000, "conversion took too long");

        QFile html(controller.lastHtmlPath());
        QVERIFY(html.open(QIODevice::ReadOnly));
        const QString raw = QString::fromUtf8(html.readAll());
        QVERIFY(raw.contains(QStringLiteral("l2h-theme")));
        QVERIFY(raw.contains(QStringLiteral("lang=\"zh-CN\"")));
        QVERIFY(raw.contains(QStringLiteral("mathjax/tex-svg.js")));
        QVERIFY(raw.contains(QStringLiteral("class=\"math")));
        QVERIFY(!raw.contains(QStringLiteral("polyfill.io")));
        QVERIFY(!raw.contains(QStringLiteral("translations/zh")));

        QFileInfo localMathJax(QFileInfo(controller.lastHtmlPath()).dir().filePath(QStringLiteral("mathjax/tex-svg.js")));
        QVERIFY(localMathJax.exists());
        QVERIFY(localMathJax.size() > 2000000);

        QTemporaryDir outDir;
        controller.setSingleFileExport(true);
        controller.requestExport(QUrl::fromLocalFile(outDir.filePath("result")));
        QSignalSpy exportSpy(&controller, &AppController::exportCompleted);
        QVERIFY(exportSpy.wait(30000));
        const auto args = exportSpy.takeFirst();
        QVERIFY2(args.at(0).toBool(), qPrintable(args.at(1).toString()));
        QVERIFY(QFileInfo::exists(outDir.filePath("result.html")));
    }

    void tex4htSvgConversion()
    {
        if (BackendCatalog::executableForEngine(Tex4htEngine).isEmpty()
            || QStandardPaths::findExecutable(QStringLiteral("dvisvgm")).isEmpty()) {
            QSKIP("htlatex or dvisvgm is not installed");
        }
        AppController controller;
        controller.setAutoPreview(false);
        controller.setEngineIndex(Tex4htEngine);
        controller.setSourceText(QStringLiteral(
            "\\documentclass{article}\n\\usepackage{amsmath}\n\\begin{document}\n"
            "\\section{Formula}\nInline $E=mc^2$.\n\\begin{equation}\\frac{1}{2}+\\frac{1}{3}=\\frac{5}{6}\\end{equation}\n"
            "\\end{document}\n"));
        QMetaObject::invokeMethod(&controller, "convertNow", Qt::QueuedConnection);
        QTRY_VERIFY_WITH_TIMEOUT(!controller.busy() && !controller.lastHtmlPath().isEmpty(), 60000);
        QFile html(controller.lastHtmlPath());
        QVERIFY(html.open(QIODevice::ReadOnly));
        const QString content = QString::fromUtf8(html.readAll());
        QVERIFY(content.contains(QStringLiteral(".svg")) || content.contains(QStringLiteral("math")));
    }

    void customCommandFailureDoesNotLeavePendingExport()
    {
        AppController controller;
        controller.setAutoPreview(false);
        controller.setEngineIndex(CustomEngine);
        controller.setCustomCommand(QStringLiteral("/bin/false {input} {output}"));
        controller.setSourceText(AppController::sampleSource());
        QSignalSpy failSpy(&controller, &AppController::conversionFinished);
        controller.requestExport(QUrl::fromLocalFile(QDir::temp().filePath("l2h-should-not-exist.html")));
        QTRY_VERIFY_WITH_TIMEOUT(failSpy.count() >= 1, 15000);
        QVERIFY(!failSpy.takeFirst().at(0).toBool());
        QVERIFY(controller.logText().contains(QStringLiteral("false")));
    }

    void fileRoundTripAndDirtyTracking()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("中文测试.tex");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("\\section{中文}\n测试内容\n");
        f.close();

        AppController controller;
        controller.setAutoPreview(false);
        QVERIFY(controller.openFilePath(path).isEmpty());
        QVERIFY(!controller.dirty());
        QCOMPARE(controller.lineCount(), 3);
        controller.setSourceText(controller.sourceText() + QStringLiteral("更多"));
        QVERIFY(controller.dirty());
        QVERIFY(controller.saveFile().isEmpty());
        QVERIFY(!controller.dirty());

        QFile check(path);
        QVERIFY(check.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(check.readAll()).contains(QStringLiteral("更多")));
    }

    void previewServerServesOnlyRegisteredRoot()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile page(dir.filePath(QStringLiteral("index.html")));
        QVERIFY(page.open(QIODevice::WriteOnly));
        page.write("<h1>ok</h1>");
        page.close();

        PreviewServer *server = PreviewServer::instance();
        const QString token = QStringLiteral("test") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
        server->registerRoot(token, dir.path());
        const QUrl base = server->urlFor(token, QStringLiteral("index.html"));
        QVERIFY(base.host() == QLatin1String("127.0.0.1"));
        QVERIFY(server->urlFor(token, QStringLiteral("index.html")).isValid());

        auto requestStatus = [&](const QByteArray &rawPath) {
            QTcpSocket socket;
            socket.connectToHost(QStringLiteral("127.0.0.1"), base.port());
            if (!socket.waitForConnected(2000)) {
                return -1;
            }
            socket.write("GET " + rawPath + " HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
            QByteArray response;
            QElapsedTimer deadline;
            deadline.start();
            while (deadline.elapsed() < 3000) {
                QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
                socket.waitForReadyRead(20);
                QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
                response.append(socket.readAll());
                if (socket.state() == QAbstractSocket::UnconnectedState && !response.isEmpty()
                    && socket.bytesAvailable() == 0) {
                    break;
                }
            }
            return QString::fromLatin1(response).section(QLatin1Char(' '), 1, 1).toInt();
        };

        QCOMPARE(requestStatus(QUrl(base).path().toUtf8()), 200);
        QVERIFY(requestStatus("/" + token.toUtf8() + "/../outside.txt") != 200);
        QVERIFY(requestStatus("/unknown-token/index.html") != 200);
    }

    void bundledLicenseResources()
    {
        AppController controller;
        const QString noticeText = controller.bundledLicenseText(QStringLiteral("notices"));
        QVERIFY(noticeText.contains(QStringLiteral("MathJax")));
        QVERIFY(noticeText.contains(QStringLiteral("LPPL")));
        QVERIFY(noticeText.contains(QStringLiteral("polyfill.io")));
        QVERIFY(controller.bundledLicenseText(QStringLiteral("gpl3")).contains(QStringLiteral("Version 3")));
        QVERIFY(controller.bundledLicenseText(QStringLiteral("lgpl3")).contains(QStringLiteral("LESSER GENERAL PUBLIC LICENSE")));
        QVERIFY(controller.bundledLicenseText(QStringLiteral("gpl2")).contains(QStringLiteral("Version 2")));
        const QString apache = controller.bundledLicenseText(QStringLiteral("apache2"));
        QVERIFY(apache.contains(QStringLiteral("Apache License")));
        QVERIFY(apache.size() > 10000);
        QVERIFY(controller.bundledLicenseText(QStringLiteral("unknown")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestCore)
#include "test_core.moc"
