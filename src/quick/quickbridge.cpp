// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#include "quickbridge.h"

#include "appcontroller.h"
#include "app_labels.h"
#include "latexhighlighter.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QQuickTextDocument>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>
#include <QUuid>

namespace l2h {

QuickBridge::QuickBridge(AppController *controller, QObject *parent)
    : QObject(parent), m_controller(controller)
{
}

QVariantMap QuickBridge::labels() const
{
    using namespace ui;
    return {
        {QStringLiteral("appTitle"), AppTitle},
        {QStringLiteral("openTex"), OpenTex},
        {QStringLiteral("saveSource"), SaveSource},
        {QStringLiteral("userGuide"), UserGuide},
        {QStringLiteral("aboutLicense"), AboutLicense},
        {QStringLiteral("guideTitle1"), GuideTitle1},
        {QStringLiteral("guideBody1"), GuideBody1},
        {QStringLiteral("guideTitle2"), GuideTitle2},
        {QStringLiteral("guideBody2"), GuideBody2},
        {QStringLiteral("guideTitle3"), GuideTitle3},
        {QStringLiteral("guideBody3"), GuideBody3},
        {QStringLiteral("panelWhat"), PanelWhat},
        {QStringLiteral("panelEdit"), PanelEdit},
        {QStringLiteral("panelDo"), PanelDo},
        {QStringLiteral("convertPreview"), ConvertPreview},
        {QStringLiteral("stop"), Stop},
        {QStringLiteral("exportHtml"), ExportHtml},
        {QStringLiteral("previewTab"), PreviewTab},
        {QStringLiteral("logTab"), LogTab},
        {QStringLiteral("openBrowser"), OpenBrowser},
        {QStringLiteral("reloadPreview"), ReloadPreview},
        {QStringLiteral("shortcutHint"), ShortcutHint},
        {QStringLiteral("engineNames"), EngineNames},
        {QStringLiteral("mathNames"), MathNames},
        {QStringLiteral("styleNames"), StyleNames},
        {QStringLiteral("snippetNames"), SnippetNames},
        {QStringLiteral("helpText"), helpText()},
        {QStringLiteral("licenseSummaryText"), licenseSummaryText()},
    };
}

bool QuickBridge::attachEditor(QObject *textEdit)
{
    if (!textEdit) {
        return false;
    }
    auto *quickDoc = qvariant_cast<QQuickTextDocument *>(textEdit->property("textDocument"));
    if (!quickDoc) {
        quickDoc = qobject_cast<QQuickTextDocument *>(textEdit->property("textDocument").value<QObject *>());
    }
    if (!quickDoc) {
        return false;
    }
    QTextDocument *doc = quickDoc->textDocument();
    if (m_highlighter && m_highlighter->document() == doc) {
        m_document = doc;
        return true;
    }
    if (m_highlighter) {
        delete m_highlighter;
    }
    m_document = doc;
    m_highlighter = new LatexHighlighter(doc);
    m_highlighter->rehighlight();
    return true;
}

bool QuickBridge::editorHasHighlighting() const
{
    if (!m_highlighter || !m_document || m_document->blockCount() == 0) {
        return false;
    }
    for (QTextBlock block = m_document->begin(); block.isValid(); block = block.next()) {
        if (!block.layout()->formats().isEmpty()) {
            return true;
        }
    }
    return false;
}

QString QuickBridge::snippetForSelection(int index, const QString &selectedText) const
{
    switch (index) {
    case 0:
        return QLatin1Char('$') + (selectedText.isEmpty() ? QStringLiteral("a + b") : selectedText)
            + QLatin1Char('$');
    case 1:
        return QStringLiteral("\\[\n")
            + (selectedText.isEmpty() ? QStringLiteral("E = mc^2") : selectedText)
            + QStringLiteral("\n\\]");
    case 2:
        return QStringLiteral("\\section{%1}\n正文内容。\n")
            .arg(selectedText.isEmpty() ? QStringLiteral("新章节") : selectedText);
    case 3:
        return QStringLiteral("\\begin{tabular}{ll}\n\\hline\n列一 & 列二 \\\\\n"
                              "\\hline\n内容一 & 内容二 \\\\\n\\hline\n\\end{tabular}\n");
    case 4:
        return QStringLiteral("\\begin{itemize}\n  \\item 第一项\n  \\item 第二项\n\\end{itemize}\n");
    case 5:
        return QStringLiteral("\\begin{figure}[htbp]\n  \\centering\n"
                              "\\includegraphics[width=0.6\\linewidth]{图片文件名}\n"
                              "  \\caption{图注}\n\\end{figure}\n");
    }
    return QString();
}

bool QuickBridge::confirmDiscardChanges()
{
    if (!m_controller->dirty() || m_selfTest) {
        return true;
    }
    QMessageBox box;
    box.setWindowTitle(QStringLiteral("保存修改"));
    box.setText(QStringLiteral("当前源码有未保存的修改。"));
    box.setInformativeText(QStringLiteral("要先把修改保存到文件吗？"));
    QPushButton *saveBtn = box.addButton(QStringLiteral("保存"), QMessageBox::AcceptRole);
    QPushButton *discardBtn = box.addButton(QStringLiteral("不保存"), QMessageBox::DestructiveRole);
    box.addButton(QStringLiteral("取消"), QMessageBox::RejectRole);
    box.exec();
    if (box.clickedButton() == discardBtn) {
        return true;
    }
    if (box.clickedButton() != saveBtn) {
        return false;
    }
    if (m_controller->filePath().isEmpty()) {
        const QString suggested = QDir::home().filePath(QStringLiteral("document.tex"));
        const QString path = QFileDialog::getSaveFileName(
            nullptr, QStringLiteral("保存 LaTeX 源码"), suggested,
            QStringLiteral("TeX 文件 (*.tex);;所有文件 (*)"));
        if (path.isEmpty()) {
            return false;
        }
        const QString err = m_controller->saveFileAs(QUrl::fromLocalFile(path));
        if (!err.isEmpty()) {
            emit noticeRequested(QStringLiteral("保存失败"), err);
            return false;
        }
        return true;
    }
    const QString err = m_controller->saveFile();
    if (!err.isEmpty()) {
        emit noticeRequested(QStringLiteral("保存失败"), err);
        return false;
    }
    return true;
}

void QuickBridge::openTexFile()
{
    if (!confirmDiscardChanges()) {
        return;
    }
    const QString startDir = m_controller->filePath().isEmpty()
        ? QDir::homePath() : QFileInfo(m_controller->filePath()).absolutePath();
    const QString path = QFileDialog::getOpenFileName(
        nullptr, QStringLiteral("打开 LaTeX 源文件"), startDir,
        QStringLiteral("TeX 文件 (*.tex *.ltx);;所有文件 (*)"));
    if (path.isEmpty()) {
        return;
    }
    const QString err = m_controller->openFilePath(path);
    if (!err.isEmpty()) {
        emit noticeRequested(QStringLiteral("无法打开文件"), err);
    }
}

void QuickBridge::saveSource(bool saveAs)
{
    if (!saveAs && !m_controller->filePath().isEmpty()) {
        const QString err = m_controller->saveFile();
        if (!err.isEmpty()) {
            emit noticeRequested(QStringLiteral("保存失败"), err);
        }
        return;
    }
    const QString suggested = m_controller->filePath().isEmpty()
        ? QDir::home().filePath(QStringLiteral("document.tex"))
        : m_controller->filePath();
    const QString path = QFileDialog::getSaveFileName(
        nullptr, QStringLiteral("保存 LaTeX 源码"), suggested,
        QStringLiteral("TeX 文件 (*.tex);;所有文件 (*)"));
    if (path.isEmpty()) {
        return;
    }
    const QString err = m_controller->saveFileAs(QUrl::fromLocalFile(path));
    if (!err.isEmpty()) {
        emit noticeRequested(QStringLiteral("保存失败"), err);
    }
}

void QuickBridge::exportHtml()
{
    const QString suggested = m_controller->filePath().isEmpty()
        ? QDir::home().filePath(QStringLiteral("latex-preview.html"))
        : QFileInfo(m_controller->filePath()).dir().filePath(
              QFileInfo(m_controller->filePath()).completeBaseName() + QStringLiteral(".html"));
    const QString path = QFileDialog::getSaveFileName(
        nullptr, QStringLiteral("导出 HTML"), suggested,
        QStringLiteral("HTML 文件 (*.html);;所有文件 (*)"));
    if (!path.isEmpty()) {
        m_controller->requestExport(QUrl::fromLocalFile(path));
    }
}

void QuickBridge::chooseCustomCss()
{
    const QString path = QFileDialog::getOpenFileName(
        nullptr, QStringLiteral("选择自定义 CSS"), QDir::homePath(),
        QStringLiteral("CSS 文件 (*.css);;所有文件 (*)"));
    if (!path.isEmpty()) {
        m_controller->setCustomCssPath(path);
    }
}

void QuickBridge::runPreviewScript(const QString &script, std::function<void(const QVariant &)> callback)
{
    const QString token = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_scriptCallbacks.insert(token, std::move(callback));
    emit previewScriptRequested(script, token);
}

void QuickBridge::receivePreviewScriptResult(const QString &token, const QVariant &result)
{
    auto it = m_scriptCallbacks.find(token);
    if (it == m_scriptCallbacks.end()) {
        return;
    }
    const auto callback = it.value();
    m_scriptCallbacks.erase(it);
    if (callback) {
        callback(result);
    }
}

} // namespace l2h
