// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>

class QRegularExpression;

class LatexHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT
public:
    explicit LatexHighlighter(QTextDocument *parent = nullptr);

protected:
    void highlightBlock(const QString &text) override;

private:
    struct Rule {
        QRegularExpression *pattern;
        QTextCharFormat format;
    };
    QVector<Rule> m_rules;
    QTextCharFormat m_commentFormat;
    QRegularExpression *m_commentPattern = nullptr;
};
