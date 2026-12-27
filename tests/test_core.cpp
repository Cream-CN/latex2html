// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#include "appcontroller.h"
#include "backendcatalog.h"
#include "html_packager.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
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
        while (!controller.lastHtmlPath().isEmpty() && controller.busy()) {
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
        QVERIFY(!raw.contains(QStringLiteral("translations/zh")));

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
};

QTEST_GUILESS_MAIN(TestCore)
#include "test_core.moc"
