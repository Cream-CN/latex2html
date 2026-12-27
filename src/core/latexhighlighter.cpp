// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#include "latexhighlighter.h"

#include <QColor>
#include <QRegularExpression>

namespace {
QTextCharFormat makeFormat(const char *hex, bool bold = false, bool italic = false)
{
    QTextCharFormat fmt;
    fmt.setForeground(QColor(QString::fromLatin1(hex)));
    fmt.setFontWeight(bold ? 700 : 400);
    fmt.setFontItalic(italic);
    return fmt;
}
} // namespace

LatexHighlighter::LatexHighlighter(QTextDocument *parent)
    : QSyntaxHighlighter(parent)
{
    m_rules.append({new QRegularExpression(QStringLiteral(R"(\\[a-zA-Z@]+\*?)")),
                    makeFormat("#0550ae")});
    m_rules.append({new QRegularExpression(QStringLiteral(R"(\\[\(\)\[\]]|\$\$?)")),
                    makeFormat("#8250df", true)});
    m_rules.append({new QRegularExpression(QStringLiteral(R"([{}\[\]])")),
                    makeFormat("#953800")});
    m_rules.append({new QRegularExpression(QStringLiteral(R"(&|\\begin\{|\\end\{)")),
                    makeFormat("#116329")});
    m_commentFormat = makeFormat("#6e7781", false, true);
    m_commentPattern = new QRegularExpression(QStringLiteral(R"((?<!\\)%[^\n]*)"));
}

void LatexHighlighter::highlightBlock(const QString &text)
{
    for (const Rule &rule : m_rules) {
        QRegularExpressionMatchIterator it = rule.pattern->globalMatch(text);
        while (it.hasNext()) {
            const QRegularExpressionMatch match = it.next();
            setFormat(match.capturedStart(), match.capturedLength(), rule.format);
        }
    }
    QRegularExpressionMatchIterator comments = m_commentPattern->globalMatch(text);
    while (comments.hasNext()) {
        const QRegularExpressionMatch match = comments.next();
        setFormat(match.capturedStart(), match.capturedLength(), m_commentFormat);
    }
}
