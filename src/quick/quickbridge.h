// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QHash>
#include <QObject>
#include <QVariantMap>

#include <functional>

class QTextDocument;
class LatexHighlighter;

namespace l2h {

class AppController;

// 连接 QML 界面与共享 AppController：文件对话框、语法高亮、片段模板和预览脚本回调。
class QuickBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap labels READ labels CONSTANT)

public:
    explicit QuickBridge(AppController *controller, QObject *parent = nullptr);

    QVariantMap labels() const;
    void setSelfTest(bool value) { m_selfTest = value; }

    Q_INVOKABLE bool attachEditor(QObject *textEdit);
    Q_INVOKABLE bool editorHasHighlighting() const;
    Q_INVOKABLE QString snippetForSelection(int index, const QString &selectedText) const;

    Q_INVOKABLE void openTexFile();
    Q_INVOKABLE void saveSource(bool saveAs);
    Q_INVOKABLE void exportHtml();
    Q_INVOKABLE void chooseCustomCss();

    void runPreviewScript(const QString &script, std::function<void(const QVariant &)> callback);
    Q_INVOKABLE void receivePreviewScriptResult(const QString &token, const QVariant &result);

signals:
    void previewScriptRequested(const QString &script, const QString &token);
    void noticeRequested(const QString &title, const QString &message);

private:
    bool confirmDiscardChanges();

    AppController *m_controller;
    LatexHighlighter *m_highlighter = nullptr;
    QTextDocument *m_document = nullptr;
    QHash<QString, std::function<void(const QVariant &)>> m_scriptCallbacks;
    int m_scriptSeq = 0;
    bool m_selfTest = false;
};

} // namespace l2h
