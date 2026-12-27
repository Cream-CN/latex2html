// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#include "mainwindow.h"
#include "codeeditor.h"

#include "appcontroller.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMetaObject>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QSplitter>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QWebEnginePage>
#include <QWebEngineView>

#include <memory>

void MainWindow::startSelfTest(const QString &screenshotPath)
{
    m_selfTest = true;
    m_controller->setAutoPreview(false);
    m_controller->setEngineIndex(l2h::PandocEngine);
    m_controller->setMathIndex(l2h::LocalMathJax);
    resize(1440, 900);
    move(20, 20);
    m_splitter->setSizes({300, 490, 590});
    show();

    struct TestState {
        QString screenshotPath;
        QElapsedTimer timer;
        int stage = 0;
        int svgCount = 0;
        qint64 exportBytes = 0;
        QMetaObject::Connection convConn;
        QMetaObject::Connection loadConn;
        QMetaObject::Connection exportConn;
        std::shared_ptr<QTemporaryDir> exportDir = std::make_shared<QTemporaryDir>();
        bool finished = false;
    };
    auto state = std::make_shared<TestState>();
    state->screenshotPath = screenshotPath.isEmpty() ? QStringLiteral("widgets-ui.png") : screenshotPath;
    state->timer.start();

    auto fail = [state](const QString &reason) {
        if (state->finished) {
            return;
        }
        state->finished = true;
        fprintf(stderr, "SELF_TEST_FAIL: %s\n", qPrintable(reason));
        fflush(stderr);
        QTimer::singleShot(100, qApp, []() { QCoreApplication::exit(2); });
    };

    QTimer *pollTimer = new QTimer(this);
    pollTimer->setInterval(250);

    QTimer::singleShot(90000, this, [fail, state]() {
        fail(QStringLiteral("自检总超时（阶段 %1）").arg(state->stage));
    });

    state->loadConn = connect(m_webView, &QWebEngineView::loadFinished, this,
                              [this, state, fail, pollTimer](bool loadOk) {
        if (state->stage != 1 || state->finished) {
            return;
        }
        const QString expectedPath = m_controller->previewUrl().path();
        if (m_webView->url().path() != expectedPath
            || m_webView->url().host() != m_controller->previewUrl().host()) {
            return;
        }
        if (!loadOk) {
            fail(QStringLiteral("WebEngine 页面加载失败：%1").arg(m_webView->url().toString()));
            return;
        }
        state->stage = 2;
        pollTimer->start();
    });

    connect(pollTimer, &QTimer::timeout, this, [this, state, fail, pollTimer]() {
        if (state->stage != 2 || state->finished) {
            pollTimer->stop();
            return;
        }
        m_webView->page()->runJavaScript(
            QStringLiteral("JSON.stringify({svg: document.querySelectorAll('mjx-container svg').length, "
                           "mj: typeof MathJax, mjd: !!(window.MathJax && MathJax.startup && MathJax.startup.document), "
                           "mathCount: (window.MathJax && MathJax.startup && MathJax.startup.document) ? MathJax.startup.document.math.length : -1, "
                           "scripts: Array.from(document.scripts).map(s => s.src || 'inline'), "
                           "text: document.body ? document.body.innerText : ''})"),
            [this, state, fail, pollTimer](const QVariant &value) {
                if (state->stage != 2 || state->finished) {
                    return;
                }
                const QJsonObject obj = QJsonDocument::fromJson(value.toString().toUtf8()).object();
                const int svgCount = obj.value(QStringLiteral("svg")).toInt();
                const QString text = obj.value(QStringLiteral("text")).toString();
                if (svgCount <= 0 || !text.contains(QStringLiteral("公式"))) {
                    if (state->timer.elapsed() > 12000) {
                        state->stage = -1;
                        pollTimer->stop();
                        fprintf(stderr, "DOM_DIAG: %s\n", qPrintable(value.toString()));
                        fail(QStringLiteral("MathJax 在 12 秒内未完成公式渲染"));
                    }
                    return;
                }
                state->svgCount = svgCount;
                state->stage = 3;
                pollTimer->stop();

                if (findChildren<QFrame *>(QStringLiteral("guideCard")).size() != 3
                    || m_splitter->count() != 3 || m_splitter->sizes().at(0) < 280) {
                    fail(QStringLiteral("三栏或三问卡片布局不符合约定"));
                    return;
                }
                m_controller->zoomIn();
                if (m_zoomLabel->text() != QStringLiteral("110%")) {
                    fail(QStringLiteral("放大后缩放比例标签未更新"));
                    return;
                }
                m_controller->resetZoom();

                m_findBarToggle->setChecked(true);
                m_findEdit->setText(QStringLiteral("公式"));
                if (!findNext() || !m_findBar->isVisible()) {
                    fail(QStringLiteral("查找功能未找到示例文本"));
                    return;
                }
                m_findBarToggle->setChecked(false);

                setRightTab(false);
                if (!m_logView->toPlainText().contains(QStringLiteral("退出码"))) {
                    fail(QStringLiteral("转换日志缺少退出码"));
                    return;
                }
                setRightTab(true);

                const QString outPath = state->exportDir->filePath(QStringLiteral("exported.html"));
                state->exportConn = connect(m_controller, &l2h::AppController::exportCompleted,
                                            this, [this, state, fail, outPath](bool ok, const QString &message) {
                    if (state->stage != 4 || state->finished) {
                        return;
                    }
                    disconnect(state->exportConn);
                    if (!ok) {
                        fail(QStringLiteral("导出失败：%1").arg(message));
                        return;
                    }
                    QFile out(outPath);
                    if (!out.open(QIODevice::ReadOnly)) {
                        fail(QStringLiteral("导出的单文件 HTML 不存在"));
                        return;
                    }
                    state->exportBytes = out.size();
                    if (out.size() < 2000000) {
                        fail(QStringLiteral("导出的单文件 HTML 体积异常：%1").arg(out.size()));
                        return;
                    }
                    const QString html = QString::fromUtf8(out.readAll());
                    if (!html.contains(QStringLiteral("<script>"))
                        || html.contains(QStringLiteral("src=\"mathjax/tex-svg.js\""))) {
                        fail(QStringLiteral("导出的单文件 HTML 未正确内嵌 MathJax"));
                        return;
                    }

                    state->stage = 5;
                    m_editor->clearFocus();
                    QTextCursor cleanCursor(m_editor->textCursor());
                    cleanCursor.clearSelection();
                    m_editor->setTextCursor(cleanCursor);
                    resize(1440, 900);
                    move(20, 20);
                    setRightTab(true);
                    QTimer::singleShot(1000, this, [this, state, fail]() {
                        if (state->finished) {
                            return;
                        }
                        const QRect geo = frameGeometry();
                        QScreen *screen = QGuiApplication::primaryScreen();
                        QPixmap shot = screen->grabWindow(0, geo.x(), geo.y(), geo.width(), geo.height());
                        if (shot.isNull() || !shot.save(state->screenshotPath, "PNG")) {
                            fail(QStringLiteral("截图保存失败：%1").arg(state->screenshotPath));
                            return;
                        }
                        const QImage img(state->screenshotPath);
                        if (img.width() < 1200 || img.height() < 750) {
                            fail(QStringLiteral("截图尺寸异常"));
                            return;
                        }
                        state->finished = true;
                        printf("SELF_TEST_OK screenshot=%s svg=%d export_bytes=%lld elapsed_ms=%lld\n",
                               qPrintable(QFileInfo(state->screenshotPath).absoluteFilePath()),
                               state->svgCount, static_cast<long long>(state->exportBytes),
                               static_cast<long long>(state->timer.elapsed()));
                        fflush(stdout);
                        QTimer::singleShot(200, qApp, []() { QCoreApplication::exit(0); });
                    });
                });

                state->stage = 4;
                m_controller->requestExport(QUrl::fromLocalFile(outPath));
            });
    });

    state->convConn = connect(m_controller, &l2h::AppController::conversionFinished, this,
                              [state, fail](bool ok, const QString &) {
        if (state->stage != 0) {
            return;
        }
        if (!ok) {
            state->finished = true;
            fprintf(stderr, "SELF_TEST_FAIL: 初始转换失败\n%s\n", qPrintable("见转换日志"));
            fflush(stderr);
            QTimer::singleShot(100, qApp, []() { QCoreApplication::exit(2); });
            return;
        }
        state->stage = 1;
    });

    QMetaObject::invokeMethod(m_controller, "convertNow", Qt::QueuedConnection);
}
