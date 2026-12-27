// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#include "quick_selftest.h"

#include "appcontroller.h"
#include "quickbridge.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QTest>
#include <QtGlobal>

#include <cstdio>
#include <memory>

namespace l2h {
namespace {

QQuickItem *findItem(QObject *root, const QByteArray &objectName)
{
    return root ? root->findChild<QQuickItem *>(QString::fromLatin1(objectName)) : nullptr;
}

bool clickItem(QWindow *window, QQuickItem *item)
{
    auto *quickWindow = qobject_cast<QQuickWindow *>(window);
    if (!quickWindow || !item || !item->isVisible()) {
        return false;
    }
    const QPointF local(item->width() / 2.0, item->height() / 2.0);
    const QPointF mapped = item->mapToItem(quickWindow->contentItem(), local);
    const QPoint pos = mapped.toPoint();
    QTest::mousePress(quickWindow, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::qWait(30);
    QTest::mouseRelease(quickWindow, Qt::LeftButton, Qt::NoModifier, pos);
    return true;
}

} // namespace

QuickSelfTest::QuickSelfTest(QWindow *window, AppController *controller, QuickBridge *bridge,
                             const QString &screenshotPath, QObject *parent)
    : QObject(parent),
      m_window(window),
      m_controller(controller),
      m_bridge(bridge),
      m_screenshotPath(screenshotPath)
{
}

void QuickSelfTest::start()
{
    auto timer = std::make_shared<QElapsedTimer>();
    timer->start();
    auto finished = std::make_shared<bool>(false);
    auto started = std::make_shared<bool>(false);
    auto probeBusy = std::make_shared<bool>(false);
    auto svgCount = std::make_shared<int>(0);
    auto exportTemp = std::make_shared<QTemporaryDir>();
    auto exportBytes = std::make_shared<qint64>(0);

    auto fail = [this, finished](const QString &reason) {
        if (*finished) {
            return;
        }
        *finished = true;
        fprintf(stderr, "SELF_TEST_FAIL: %s\n", qPrintable(reason));
        fflush(stderr);
        QCoreApplication::exit(2);
    };

    auto *overallTimeout = new QTimer(this);
    overallTimeout->setSingleShot(true);
    overallTimeout->setInterval(60000);
    connect(overallTimeout, &QTimer::timeout, this, [fail]() { fail(QStringLiteral("自检 60 秒总超时")); });
    overallTimeout->start();

    auto *pollTimer = new QTimer(this);
    pollTimer->setInterval(250);

    auto runExportPhase = [this, fail, finished, timer, exportBytes, svgCount, exportTemp]() {
        if (!exportTemp->isValid()) {
            fail(QStringLiteral("无法创建自检临时目录"));
            return;
        }
        const QString outPath = exportTemp->filePath(QStringLiteral("exported.html"));
        auto conn = std::make_shared<QMetaObject::Connection>();
        *conn = connect(m_controller, &AppController::exportCompleted, this,
                        [this, outPath, fail, finished, timer, exportBytes, svgCount, conn](bool ok, const QString &message) {
                            disconnect(*conn);
                            if (!ok) {
                                fail(QStringLiteral("导出失败：%1").arg(message));
                                return;
                            }
                            QFile out(outPath);
                            if (!out.open(QIODevice::ReadOnly)) {
                                fail(QStringLiteral("导出的 HTML 不存在"));
                                return;
                            }
                            *exportBytes = out.size();
                            const QString raw = QString::fromUtf8(out.readAll());
                            out.close();
                            if (*exportBytes < 2000000 || !raw.contains(QStringLiteral("<script>"))
                                || raw.contains(QStringLiteral("src=\"mathjax/tex-svg.js\""))) {
                                fail(QStringLiteral("导出的单文件 HTML 未正确内嵌 MathJax"));
                                return;
                            }

                            auto *quickWindow = qobject_cast<QQuickWindow *>(m_window);
                            if (!quickWindow) {
                                fail(QStringLiteral("找不到 QQuickWindow"));
                                return;
                            }
                            m_window->resize(1440, 900);
                            m_window->setPosition(20, 20);
                            QTimer::singleShot(1200, this, [this, quickWindow, fail, finished, timer, exportBytes, svgCount]() {
                                if (*finished) {
                                    return;
                                }
                                const QImage img = quickWindow->grabWindow();
                                if (img.isNull()) {
                                    fail(QStringLiteral("QQuickWindow 截图为空"));
                                    return;
                                }
                                const QFileInfo info(m_screenshotPath);
                                QDir().mkpath(info.absolutePath());
                                if (!img.save(m_screenshotPath, "PNG")) {
                                    fail(QStringLiteral("截图保存失败：%1").arg(m_screenshotPath));
                                    return;
                                }
                                if (img.width() < 1200 || img.height() < 750) {
                                    fail(QStringLiteral("截图尺寸异常"));
                                    return;
                                }
                                *finished = true;
                                printf("SELF_TEST_OK screenshot=%s svg=%d export_bytes=%lld elapsed_ms=%lld\n",
                                       qPrintable(info.absoluteFilePath()), *svgCount,
                                       static_cast<long long>(*exportBytes),
                                       static_cast<long long>(timer->elapsed()));
                                fflush(stdout);
                                QCoreApplication::exit(0);
                            });
                        });
        m_controller->requestExport(QUrl::fromLocalFile(outPath));
    };

    auto runInteractions = [this, started, fail, timer, svgCount, runExportPhase]() {
        if (*started) {
            return;
        }
        *started = true;
        QQuickItem *left = findItem(m_window, "leftPanel");
        QQuickItem *center = findItem(m_window, "centerPanel");
        QQuickItem *right = findItem(m_window, "rightPanel");
        const qreal leftW = left ? left->width() : 0;
        const qreal centerW = center ? center->width() : 0;
        const qreal rightW = right ? right->width() : 0;
        if (leftW < 279 || leftW > 381 || centerW < 320 || rightW < 360) {
            fail(QStringLiteral("三栏宽度不符合约定：%1/%2/%3").arg(leftW).arg(centerW).arg(rightW));
            return;
        }
        for (int i = 0; i < 3; ++i) {
            QQuickItem *card = findItem(m_window, QByteArray("guideCard") + QByteArray::number(i));
            if (!card || card->height() < 60 || card->height() > 68 || card->width() < 200) {
                fail(QStringLiteral("第 %1 张提示卡尺寸异常：%2x%3")
                         .arg(i + 1).arg(card ? card->width() : -1).arg(card ? card->height() : -1));
                return;
            }
        }
        QObject *repeater = findItem(m_window, "lineNumberRepeater");
        if (!repeater || repeater->property("count").toInt() != m_controller->lineCount()) {
            fail(QStringLiteral("行号数量与源码行数不一致"));
            return;
        }
        if (!m_bridge->editorHasHighlighting()) {
            fail(QStringLiteral("LaTeX 语法高亮未生效"));
            return;
        }

        clickItem(m_window, findItem(m_window, "zoomInButton"));
        QTimer::singleShot(150, this, [this, fail, timer, svgCount, runExportPhase]() {
            QQuickItem *zoomLabel = findItem(m_window, "zoomLabel");
            if (!zoomLabel || zoomLabel->property("text").toString() != QLatin1String("110%")) {
                fail(QStringLiteral("放大按钮未把缩放标签变为 110%（当前 %1）")
                         .arg(zoomLabel ? zoomLabel->property("text").toString() : QString("null")));
                return;
            }
            m_controller->resetZoom();

            QTimer::singleShot(120, this, [this, fail, timer, svgCount, runExportPhase]() {
                QQuickItem *zoomLabel2 = findItem(m_window, "zoomLabel");
                if (!zoomLabel2 || zoomLabel2->property("text").toString() != QLatin1String("100%")) {
                    fail(QStringLiteral("缩放复位后标签不是 100%"));
                    return;
                }

                clickItem(m_window, findItem(m_window, "findToggleButton"));
                QTimer::singleShot(80, this, [this, fail, timer, svgCount, runExportPhase]() {
                    QQuickItem *findBar = findItem(m_window, "findBar");
                    QQuickItem *findField = findItem(m_window, "findField");
                    if (!findBar || !findBar->isVisible() || !findField) {
                        fail(QStringLiteral("点击查找替换按钮后查找栏未展开"));
                        return;
                    }
                    findField->setProperty("text", QStringLiteral("公式"));
                    clickItem(m_window, findItem(m_window, "findNextButton"));
                    QTimer::singleShot(120, this, [this, fail, timer, svgCount, runExportPhase]() {
                        QQuickItem *editor = findItem(m_window, "codeEditor");
                        if (!editor || editor->property("selectedText").toString() != QStringLiteral("公式")) {
                            fail(QStringLiteral("查找“公式”没有选中正文里的词"));
                            return;
                        }
                        QMetaObject::invokeMethod(m_window, "closeFindBar");
                        QTimer::singleShot(100, this, [this, fail, timer, svgCount, runExportPhase]() {
                            QQuickItem *findBar2 = findItem(m_window, "findBar");
                            if (!findBar2 || findBar2->isVisible()) {
                                fail(QStringLiteral("关闭查找栏后仍可见"));
                                return;
                            }

                            clickItem(m_window, findItem(m_window, "logTabButton"));
                            QTimer::singleShot(100, this, [this, fail, timer, svgCount, runExportPhase]() {
                                QQuickItem *logView = findItem(m_window, "logView");
                                if (!logView || !logView->isVisible()
                                    || !logView->property("text").toString().contains(QStringLiteral("退出码"))) {
                                    fail(QStringLiteral("转换日志页不可见或缺少退出码"));
                                    return;
                                }
                                clickItem(m_window, findItem(m_window, "previewTabButton"));
                                QTimer::singleShot(100, this, [this, fail, runExportPhase]() {
                                    clickItem(m_window, findItem(m_window, "btnAbout"));
                                    QTimer::singleShot(120, this, [this, fail, runExportPhase]() {
                                        QQuickItem *modalText = findItem(m_window, "modalTextArea");
                                        if (m_window->property("modalKind").toString() != QLatin1String("about")
                                            || !modalText
                                            || !modalText->property("text").toString().contains(QStringLiteral("MathJax"))) {
                                            fail(QStringLiteral("关于与许可弹窗未正常显示摘要"));
                                            return;
                                        }
                                        clickItem(m_window, findItem(m_window, "licenseDocApache"));
                                        QTimer::singleShot(100, this, [this, fail, modalText, runExportPhase]() {
                                            if (modalText->property("text").toString().size() < 10000) {
                                                fail(QStringLiteral("许可弹窗未加载 Apache-2.0 原文"));
                                                return;
                                            }
                                            clickItem(m_window, findItem(m_window, "modalCloseButton"));
                                            QTimer::singleShot(100, this, [this, fail, runExportPhase]() {
                                                if (!m_window->property("modalKind").toString().isEmpty()) {
                                                    fail(QStringLiteral("许可弹窗关闭按钮无效"));
                                                    return;
                                                }
                                                runExportPhase();
                                            });
                                        });
                                    });
                                });
                            });
                        });
                    });
                });
            });
        });
    };

    connect(pollTimer, &QTimer::timeout, this,
            [this, pollTimer, finished, started, probeBusy, svgCount, runInteractions]() {
                if (*finished || *started || *probeBusy || m_controller->busy()) {
                    return;
                }
                *probeBusy = true;
                m_bridge->runPreviewScript(
                    QStringLiteral(
                        "({svg: document.querySelectorAll('mjx-container svg').length, "
                        "text: document.body ? document.body.innerText.slice(0, 4000) : ''})"),
                    [finished, started, probeBusy, svgCount, runInteractions](const QVariant &value) {
                        *probeBusy = false;
                        if (*finished || *started) {
                            return;
                        }
                        QVariantMap map = value.toMap();
                        if (map.isEmpty() && value.canConvert<QString>()) {
                            const QString str = value.toString();
                            map.insert(QStringLiteral("raw"), str);
                        }
                        const int svgs = map.value(QStringLiteral("svg")).toInt();
                        const QString text = map.value(QStringLiteral("text")).toString();
                        if (svgs <= 0 || !text.contains(QStringLiteral("公式"))) {
                            return;
                        }
                        *svgCount = svgs;
                        runInteractions();
                    });
            });

    m_controller->setAutoPreview(false);
    m_controller->loadSample();
    m_controller->convertNow();
    pollTimer->start();
}

} // namespace l2h
