// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#include "html_packager.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QUrl>
#include <algorithm>

namespace l2h {

static bool readTextFile(const QString &path, QString *content)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    *content = QString::fromUtf8(file.readAll());
    return true;
}

static bool writeTextFile(const QString &path, const QString &content, QString *error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) {
            *error = QStringLiteral("无法写入文件：%1").arg(file.errorString());
        }
        return false;
    }
    const QByteArray data = content.toUtf8();
    if (file.write(data) != data.size() || !file.commit()) {
        if (error) {
            *error = QStringLiteral("保存文件失败：%1").arg(file.errorString());
        }
        return false;
    }
    return true;
}

static QString localPathFromReference(const QString &ref, const QString &baseDir)
{
    if (ref.startsWith(QStringLiteral("data:"), Qt::CaseInsensitive)
        || ref.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive)
        || ref.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)
        || ref.startsWith(QStringLiteral("//")) || ref.startsWith(QLatin1Char('#'))) {
        return QString();
    }
    const QUrl url(ref);
    if (url.scheme() == QLatin1String("file")) {
        return url.toLocalFile();
    }
    const QString cleanRef = ref.section(QLatin1Char('#'), 0, 0).section(QLatin1Char('?'), 0, 0);
    if (cleanRef.isEmpty()) {
        return QString();
    }
    return QDir::cleanPath(QDir(baseDir).absoluteFilePath(cleanRef));
}

static QString fileToDataUri(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QString();
    }
    const QMimeDatabase db;
    QString mime = db.mimeTypeForFile(path).name();
    if (mime.isEmpty() || mime == QLatin1String("application/octet-stream")) {
        mime = QStringLiteral("application/octet-stream");
    }
    return QStringLiteral("data:%1;base64,%2").arg(mime, QString::fromLatin1(file.readAll().toBase64()));
}

static QString embedCssUrls(const QString &css, const QString &cssDir)
{
    static const QRegularExpression urlRe(
        QStringLiteral(R"REGEX(url\(\s*(['"]?)([^'")]+)\1\s*\))REGEX"),
        QRegularExpression::CaseInsensitiveOption);
    QString result = css;
    QList<QPair<QString, QString>> replacements;
    QRegularExpressionMatchIterator it = urlRe.globalMatch(css);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QString local = localPathFromReference(m.captured(2).trimmed(), cssDir);
        if (!local.isEmpty() && QFileInfo::exists(local)) {
            const QString dataUri = fileToDataUri(local);
            if (!dataUri.isEmpty()) {
                replacements.append({m.captured(0), QStringLiteral("url(") + dataUri + QLatin1Char(')')});
            }
        }
    }
    for (const auto &pair : replacements) {
        result.replace(pair.first, pair.second);
    }
    return result;
}

QString HtmlPackager::themeCss(int styleIndex)
{
    const QString base = QStringLiteral(R"CSS(
:root { color-scheme: light; }
html { background: #ffffff; }
body.l2h-body, body { color: #1f2328; line-height: 1.75; font-size: 16px; margin: 0 auto; padding: 32px 36px 64px; }
h1, h2, h3, h4 { line-height: 1.35; margin-top: 1.6em; margin-bottom: 0.55em; font-weight: 650; }
h1 { font-size: 1.85em; } h2 { font-size: 1.42em; } h3 { font-size: 1.18em; }
p { margin: 0.65em 0; }
a { color: #1f6feb; text-decoration: none; } a:hover { text-decoration: underline; }
img, svg { max-width: 100%; }
table { border-collapse: collapse; margin: 1.2em 0; width: auto; max-width: 100%; }
th, td { padding: 7px 13px; border: 1px solid #d8dee4; text-align: left; }
th { background: #f6f8fa; font-weight: 600; }
blockquote { margin: 1em 0; padding: 2px 16px; color: #57606a; border-left: 4px solid #d0d7de; }
pre { background: #f6f8fa; border: 1px solid #eaeef2; border-radius: 6px; padding: 12px 14px; overflow-x: auto; }
code { font-family: "JetBrains Mono", "Cascadia Code", Consolas, "Noto Sans Mono CJK SC", monospace; font-size: 0.92em; }
:not(pre) > code { background: #f6f8fa; border-radius: 4px; padding: 1px 5px; }
.math.inline { font-size: 1.05em; }
.math.display { display: block; margin: 1.2em 0; overflow-x: auto; text-align: center; }
mjx-container svg { max-width: none; }
)CSS");

    if (styleIndex == PaperStyle) {
        return base + QStringLiteral(R"CSS(body { font-family: "Noto Serif CJK SC", "Source Han Serif SC", Georgia, serif; max-width: 780px; font-size: 17px; } h1 { text-align: center; } h2 { font-weight: 700; } th { background: transparent; border-top: 2px solid #333; border-bottom: 1px solid #555; } td { border-width: 0 0 1px 0; border-color: #ddd; } tr:last-child td { border-bottom: 2px solid #333; })CSS");
    }
    if (styleIndex == NarrowStyle) {
        return base + QStringLiteral(R"CSS(body { font-family: "Noto Sans CJK SC", "Microsoft YaHei", system-ui, sans-serif; max-width: 640px; font-size: 15px; line-height: 1.8; } h1 { font-size: 1.65em; border-bottom: 1px solid #e5e7eb; padding-bottom: .35em; })CSS");
    }
    return base + QStringLiteral(R"CSS(body { font-family: system-ui, -apple-system, "Segoe UI", "Noto Sans CJK SC", "Microsoft YaHei", sans-serif; max-width: 860px; })CSS");
}

QString HtmlPackager::prepareForPreview(const QString &html,
                                        const ConversionOptions &options,
                                        QString *warning)
{
    QString out = html;
    static const QRegularExpression polyfillRe(
        QStringLiteral(R"HTML(<script\b[^>]*\bsrc\s*=\s*["'][^"']*polyfill\.io[^"']*["'][^>]*>\s*</script\s*>)HTML"),
        QRegularExpression::CaseInsensitiveOption);
    out.remove(polyfillRe);

    QRegularExpression htmlTag(QStringLiteral("<html\\b[^>]*>"),
                               QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = htmlTag.match(out);
    if (m.hasMatch() && !m.captured(0).contains(
            QRegularExpression(QStringLiteral("lang\\s*=\\s*[\"'][^\"']+[\"']")))) {
        QString tag = m.captured(0);
        static const QRegularExpression emptyLang(
            QStringLiteral("lang\\s*=\\s*([\"'])\\s*\\1"));
        if (emptyLang.match(tag).hasMatch()) {
            tag.replace(emptyLang, QStringLiteral("lang=\"zh-CN\""));
        } else {
            tag.chop(1);
            tag += QStringLiteral(" lang=\"zh-CN\">");
        }
        out.replace(m.capturedStart(), m.capturedLength(), tag);
    }

    QString extraCss;
    if (!options.customCssPath.trimmed().isEmpty()) {
        QString customCss;
        if (readTextFile(options.customCssPath, &customCss)) {
            extraCss = embedCssUrls(customCss, QFileInfo(options.customCssPath).absolutePath());
        } else if (warning) {
            *warning = QStringLiteral("读取自定义 CSS 失败：%1").arg(options.customCssPath);
        }
    }
    const QString styleBlock = QStringLiteral("\n<style id=\"l2h-theme\">\n")
        + themeCss(options.styleIndex) + QLatin1Char('\n') + extraCss
        + QStringLiteral("\n</style>\n");

    QRegularExpression headEnd(QStringLiteral("</head>"),
                               QRegularExpression::CaseInsensitiveOption);
    if (out.contains(headEnd)) {
        out.replace(headEnd, styleBlock + QStringLiteral("</head>"));
    } else {
        out.prepend(styleBlock);
    }
    return out;
}

bool HtmlPackager::writeSingleFile(const QString &sourceHtmlPath,
                                   QString *outHtml,
                                   QString *error)
{
    QString html;
    const QString htmlDir = QFileInfo(sourceHtmlPath).absolutePath();
    if (!readTextFile(sourceHtmlPath, &html)) {
        if (error) {
            *error = QStringLiteral("读取生成的 HTML 失败：%1").arg(sourceHtmlPath);
        }
        return false;
    }

    static const QRegularExpression linkRe(
        QStringLiteral(R"(<link\b[^>]*>)"), QRegularExpression::CaseInsensitiveOption);
    QList<QPair<QPair<int, int>, QString>> edits;

    QRegularExpressionMatchIterator links = linkRe.globalMatch(html);
    while (links.hasNext()) {
        const QRegularExpressionMatch m = links.next();
        const QString tag = m.captured(0);
        static const QRegularExpression hrefRe(
            QStringLiteral("href\\s*=\\s*([\"'])(.*?)\\1"),
            QRegularExpression::CaseInsensitiveOption);
        const auto hm = hrefRe.match(tag);
        if (!hm.hasMatch()) {
            continue;
        }
        const QString local = localPathFromReference(hm.captured(2), htmlDir);
        if (local.isEmpty() || !QFileInfo::exists(local)) {
            continue;
        }
        QString css;
        readTextFile(local, &css);
        css = embedCssUrls(css, QFileInfo(local).absolutePath());
        edits.append({{m.capturedStart(), m.capturedLength()},
                      QStringLiteral("<style>\n") + css + QStringLiteral("\n</style>")});
    }

    static const QRegularExpression scriptRe(
        QStringLiteral(R"(<script\b[^>]*\bsrc\s*=\s*["'][^"']+["'][^>]*>\s*</script\s*>)"),
        QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatchIterator scripts = scriptRe.globalMatch(html);
    while (scripts.hasNext()) {
        const QRegularExpressionMatch m = scripts.next();
        static const QRegularExpression srcRe(
            QStringLiteral("src\\s*=\\s*([\"'])(.*?)\\1"),
            QRegularExpression::CaseInsensitiveOption);
        const auto sm = srcRe.match(m.captured(0));
        const QString local = localPathFromReference(sm.captured(2), htmlDir);
        if (local.isEmpty() || !QFileInfo::exists(local)) {
            continue;
        }
        QString js;
        readTextFile(local, &js);
        js.replace(QStringLiteral("</script"), QStringLiteral("<\\/script"));
        edits.append({{m.capturedStart(), m.capturedLength()},
                      QStringLiteral("<script>\n") + js + QStringLiteral("\n</script>")});
    }

    static const QRegularExpression imgRe(
        QStringLiteral(R"(<img\b[^>]*>)"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression imgSrcRe(
        QStringLiteral("src\\s*=\\s*([\"'])(.*?)\\1"),
        QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatchIterator imgs = imgRe.globalMatch(html);
    while (imgs.hasNext()) {
        const QRegularExpressionMatch m = imgs.next();
        const QString tag = m.captured(0);
        const auto sm = imgSrcRe.match(tag);
        if (!sm.hasMatch()) {
            continue;
        }
        const QString local = localPathFromReference(sm.captured(2), htmlDir);
        if (local.isEmpty() || !QFileInfo::exists(local)) {
            continue;
        }
        const QString dataUri = fileToDataUri(local);
        if (dataUri.isEmpty()) {
            continue;
        }
        QString newTag = tag;
        newTag.replace(sm.captured(0), QStringLiteral("src=\"") + dataUri + QLatin1Char('"'));
        edits.append({{m.capturedStart(), m.capturedLength()}, newTag});
    }

    std::sort(edits.begin(), edits.end(), [](const auto &a, const auto &b) {
        return a.first.first > b.first.first;
    });
    for (const auto &edit : edits) {
        html.replace(edit.first.first, edit.first.second, edit.second);
    }
    *outHtml = html;
    static const QRegularExpression polyfillRe(
        QStringLiteral(R"HTML(<script\b[^>]*\bsrc\s*=\s*["'][^"']*polyfill\.io[^"']*["'][^>]*>\s*</script\s*>)HTML"),
        QRegularExpression::CaseInsensitiveOption);
    outHtml->remove(polyfillRe);
    return true;
}

bool HtmlPackager::exportHtml(const QString &sourceHtmlPath,
                              const QString &targetHtmlPath,
                              bool singleFile,
                              QString *error)
{
    if (singleFile) {
        QString packed;
        if (!writeSingleFile(sourceHtmlPath, &packed, error)) {
            return false;
        }
        return writeTextFile(targetHtmlPath, packed, error);
    }

    const QFileInfo targetInfo(targetHtmlPath);
    const QDir targetDir(targetInfo.absolutePath());
    const QString assetFolderName = targetInfo.completeBaseName() + QStringLiteral("_files");
    const QString assetFolderPath = targetDir.filePath(assetFolderName);
    if (!QDir().mkpath(assetFolderPath)) {
        if (error) {
            *error = QStringLiteral("无法创建资源目录：%1").arg(assetFolderPath);
        }
        return false;
    }

    const QDir sourceDir(QFileInfo(sourceHtmlPath).absolutePath());
    const QStringList ignoredSuffixes = {
        QStringLiteral("tex"), QStringLiteral("log"), QStringLiteral("aux"),
        QStringLiteral("dvi"), QStringLiteral("4ct"), QStringLiteral("4tc"),
        QStringLiteral("idv"), QStringLiteral("lg"), QStringLiteral("tmp"),
        QStringLiteral("xref"),
    };
    QDirIterator it(sourceDir.absolutePath(),
                    QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString filePath = it.next();
        const QFileInfo fi(filePath);
        if (fi.absoluteFilePath() == QFileInfo(sourceHtmlPath).absoluteFilePath()
            || ignoredSuffixes.contains(fi.suffix().toLower())) {
            continue;
        }
        const QString rel = sourceDir.relativeFilePath(fi.absoluteFilePath());
        const QString dest = QDir(assetFolderPath).filePath(rel);
        QDir().mkpath(QFileInfo(dest).absolutePath());
        if (QFileInfo::exists(dest)) {
            QFile::remove(dest);
        }
        QFile::copy(fi.absoluteFilePath(), dest);
    }

    QString html;
    if (!readTextFile(sourceHtmlPath, &html)) {
        if (error) {
            *error = QStringLiteral("读取生成的 HTML 失败：%1").arg(sourceHtmlPath);
        }
        return false;
    }

    static const QRegularExpression attrRe(
        QStringLiteral("((?:src|href)\\s*=\\s*[\"'])([^\"']+)([\"'])"),
        QRegularExpression::CaseInsensitiveOption);
    QString rewritten = html;
    QRegularExpressionMatchIterator mit = attrRe.globalMatch(html);
    QList<QPair<QPair<int, int>, QString>> edits;
    while (mit.hasNext()) {
        const auto m = mit.next();
        const QString ref = m.captured(2);
        if (!ref.startsWith(QStringLiteral("http"), Qt::CaseInsensitive)
            && !ref.startsWith(QStringLiteral("data:"), Qt::CaseInsensitive)
            && !ref.startsWith(QStringLiteral("//")) && !ref.startsWith(QLatin1Char('#'))
            && !ref.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive)) {
            edits.append({{m.capturedStart(), m.capturedLength()},
                          m.captured(1) + assetFolderName + QLatin1Char('/') + ref + m.captured(3)});
        }
    }
    for (int i = edits.size() - 1; i >= 0; --i) {
        rewritten.replace(edits.at(i).first.first,
                          edits.at(i).first.second,
                          edits.at(i).second);
    }
    return writeTextFile(targetHtmlPath, rewritten, error);
}

} // namespace l2h
