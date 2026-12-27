// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#include "appcontroller.h"

#include "backendcatalog.h"
#include "html_packager.h"
#include "preview_server.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QProcess>
#include <QSaveFile>
#include <QSettings>
#include <QTextStream>
#include <QUuid>
#include <QUrlQuery>
#include <QtGlobal>

static void ensureCoreResourcesRegistered()
{
    Q_INIT_RESOURCE(core_resources);
}

namespace l2h {

AppController::AppController(QObject *parent)
    : QObject(parent)
{
    ensureCoreResourcesRegistered();
    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::SeparateChannels);

    connect(m_process, &QProcess::readyReadStandardOutput, this, [this]() {
        appendLog(QString::fromUtf8(m_process->readAllStandardOutput()));
    });
    connect(m_process, &QProcess::readyReadStandardError, this, [this]() {
        appendLog(QString::fromUtf8(m_process->readAllStandardError()));
    });
    connect(m_process, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
            this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
                handleProcessFinished(m_runId, exitCode, exitStatus);
            });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || !m_busy) {
            return;
        }
        appendLog(QStringLiteral("\n[无法启动程序] %1\n").arg(m_process->errorString()));
        m_timeoutTimer.stop();
        m_activeJobDir.clear();
        setBusy(false);
        setStatus(QStringLiteral("转换工具启动失败：%1").arg(m_process->errorString()), false);
        m_pendingExportPath.clear();
        emit conversionFinished(false, QString());
    });

    m_timeoutTimer.setSingleShot(true);
    m_timeoutTimer.setInterval(90000);
    connect(&m_timeoutTimer, &QTimer::timeout, this, [this]() {
        appendLog(QStringLiteral("\n[超时] 转换超过 90 秒，已停止。\n"));
        cancelConversion();
        setStatus(QStringLiteral("转换超时（超过 90 秒）"), false);
        emit conversionFinished(false, QString());
    });

    m_autoTimer.setSingleShot(true);
    m_autoTimer.setInterval(1000);
    connect(&m_autoTimer, &QTimer::timeout, this, [this]() {
        if (!m_sourceText.trimmed().isEmpty()) {
            convertNow();
        }
    });

    loadSettings();
}

AppController::~AppController()
{
    saveSettings();
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(1000);
    }
}

void AppController::loadSettings()
{
    QSettings s(QStringLiteral("Cream-CN"), QStringLiteral("latex2html"));
    m_options.engineIndex = qBound(0, s.value(QStringLiteral("engineIndex"), 0).toInt(), 2);
    m_options.mathIndex = qBound(0, s.value(QStringLiteral("mathIndex"), 0).toInt(), 3);
    m_options.styleIndex = qBound(0, s.value(QStringLiteral("styleIndex"), 0).toInt(), 2);
    m_options.autoPreview = s.value(QStringLiteral("autoPreview"), true).toBool();
    m_options.singleFileExport = s.value(QStringLiteral("singleFileExport"), true).toBool();
    m_options.customCommand = s.value(QStringLiteral("customCommand")).toString();
    m_options.customCssPath = s.value(QStringLiteral("customCssPath")).toString();
}

void AppController::saveSettings() const
{
    QSettings s(QStringLiteral("Cream-CN"), QStringLiteral("latex2html"));
    s.setValue(QStringLiteral("engineIndex"), m_options.engineIndex);
    s.setValue(QStringLiteral("mathIndex"), m_options.mathIndex);
    s.setValue(QStringLiteral("styleIndex"), m_options.styleIndex);
    s.setValue(QStringLiteral("autoPreview"), m_options.autoPreview);
    s.setValue(QStringLiteral("singleFileExport"), m_options.singleFileExport);
    s.setValue(QStringLiteral("customCommand"), m_options.customCommand);
    s.setValue(QStringLiteral("customCssPath"), m_options.customCssPath);
}

QString AppController::sampleSource()
{
    return QStringLiteral(R"(\documentclass{article}
\usepackage{amsmath}
\usepackage{amssymb}
\title{LaTeX 转 HTML 示例}
\author{}
\date{}

\begin{document}
\maketitle

\section{公式}
行内公式 $E = mc^2$ 会和正文排在同一行，行间公式单独居中显示：
\begin{equation}
\int_0^1 x^2 \,\mathrm{d}x = \frac{1}{3}, \qquad \sum_{k=1}^{n} k = \frac{n(n+1)}{2}.
\end{equation}

\section{表格与列表}
一个简单的对照表：
\begin{center}
\begin{tabular}{llr}
名称 & 说明 & 数值 \\
\hline
线性项 & 一阶项 & 12 \\
平方项 & 二阶项 & 8 \\
\end{tabular}
\end{center}

\begin{itemize}
  \item 在左边换公式或页面样式，预览会跟着变。
  \item 在中间直接改这段文字，然后按 \texttt{Ctrl+Enter}。
  \item 确认无误后导出 HTML，拷到别的电脑也能打开。
\end{itemize}

\section{代码片段}
\begin{verbatim}
pandoc input.tex -t html5 -s -o output.html
\end{verbatim}

\end{document}
)");
}

QString AppController::localPathFromUrl(const QUrl &url)
{
    if (url.isLocalFile()) {
        return url.toLocalFile();
    }
    if (url.scheme().isEmpty()) {
        return QDir::cleanPath(url.toString());
    }
    return QString();
}

QString AppController::documentTitle() const
{
    QString name = m_filePath.isEmpty()
        ? QStringLiteral("未选择文件")
        : QFileInfo(m_filePath).fileName();
    if (dirty()) {
        name += QStringLiteral(" *");
    }
    return name;
}

void AppController::setSourceText(const QString &text)
{
    if (m_sourceText == text) {
        return;
    }
    const bool wasDirty = dirty();
    m_sourceText = text;
    emit sourceTextChanged();
    if (wasDirty != dirty()) {
        emit dirtyChanged();
    }
    scheduleAutoPreview();
}

void AppController::setEngineIndex(int value)
{
    value = qBound(0, value, 2);
    if (m_options.engineIndex == value) {
        return;
    }
    m_options.engineIndex = value;
    emit engineIndexChanged();
    emit backendStatusChanged();
    scheduleAutoPreview();
}

void AppController::setMathIndex(int value)
{
    value = qBound(0, value, 3);
    if (m_options.mathIndex == value) {
        return;
    }
    m_options.mathIndex = value;
    emit mathIndexChanged();
    scheduleAutoPreview();
}

void AppController::setStyleIndex(int value)
{
    value = qBound(0, value, 2);
    if (m_options.styleIndex == value) {
        return;
    }
    m_options.styleIndex = value;
    emit styleIndexChanged();
    scheduleAutoPreview();
}

void AppController::setAutoPreview(bool value)
{
    if (m_options.autoPreview == value) {
        return;
    }
    m_options.autoPreview = value;
    if (!value) {
        m_autoTimer.stop();
    }
    emit autoPreviewChanged();
}

void AppController::setSingleFileExport(bool value)
{
    if (m_options.singleFileExport == value) {
        return;
    }
    m_options.singleFileExport = value;
    emit singleFileExportChanged();
}

void AppController::setCustomCommand(const QString &value)
{
    if (m_options.customCommand == value) {
        return;
    }
    m_options.customCommand = value;
    emit customCommandChanged();
    emit backendStatusChanged();
    scheduleAutoPreview();
}

void AppController::setCustomCssPath(const QString &value)
{
    if (m_options.customCssPath == value) {
        return;
    }
    m_options.customCssPath = value;
    emit customCssPathChanged();
    scheduleAutoPreview();
}

void AppController::setCursorLine(int line)
{
    line = qMax(1, line);
    if (m_cursorLine != line) {
        m_cursorLine = line;
        emit cursorLineChanged();
    }
}

QString AppController::backendStatus() const
{
    return BackendCatalog::backendStatusText(m_options.engineIndex, m_options.customCommand);
}

bool AppController::backendAvailable() const
{
    return BackendCatalog::backendAvailable(m_options.engineIndex, m_options.customCommand);
}

void AppController::setBusy(bool busy)
{
    if (m_busy != busy) {
        m_busy = busy;
        emit busyChanged();
    }
}

void AppController::setStatus(const QString &text, bool ok)
{
    if (m_statusText != text || m_statusOk != ok) {
        m_statusText = text;
        m_statusOk = ok;
        emit statusTextChanged();
    }
}

void AppController::appendLog(const QString &chunk)
{
    m_logText.append(chunk);
    if (m_logText.size() > 200000) {
        m_logText = m_logText.right(160000);
    }
    emit logTextChanged();
}

void AppController::scheduleAutoPreview()
{
    if (!m_options.autoPreview || m_sourceText.trimmed().isEmpty()) {
        return;
    }
    m_autoTimer.start();
}

QString AppController::openFile(const QUrl &url)
{
    return openFilePath(localPathFromUrl(url));
}

QString AppController::openFilePath(const QString &path)
{
    if (path.trimmed().isEmpty()) {
        return QStringLiteral("文件路径为空");
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QStringLiteral("打不开文件：%1").arg(file.errorString());
    }
    QTextStream in(&file);
    in.setAutoDetectUnicode(true);
    const QString text = in.readAll();
    m_autoTimer.stop();
    if (dirty() && m_filePath.isEmpty()) {
        // 调用方负责在打开新文件前确认是否放弃当前未保存修改。
    }
    m_filePath = QFileInfo(path).absoluteFilePath();
    m_sourceText = text;
    m_savedText = text;
    emit filePathChanged();
    emit sourceTextChanged();
    emit dirtyChanged();
    emit externalTextLoaded(text);
    setStatus(QStringLiteral("已打开 %1").arg(QFileInfo(path).fileName()));
    appendLog(QStringLiteral("\n[打开文件] %1\n").arg(m_filePath));
    scheduleAutoPreview();
    return QString();
}

QString AppController::saveFile()
{
    if (m_filePath.isEmpty()) {
        return QStringLiteral("还没有文件路径，请选择保存位置");
    }
    QString error;
    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        return QStringLiteral("无法保存：%1").arg(file.errorString());
    }
    const QByteArray data = m_sourceText.toUtf8();
    if (file.write(data) != data.size() || !file.commit()) {
        return QStringLiteral("写入文件失败：%1").arg(file.errorString());
    }
    m_savedText = m_sourceText;
    emit dirtyChanged();
    setStatus(QStringLiteral("源码已保存"));
    emit fileSaved(m_filePath);
    return QString();
}

QString AppController::saveFileAs(const QUrl &url)
{
    const QString path = localPathFromUrl(url);
    if (path.isEmpty()) {
        return QStringLiteral("保存路径无效");
    }
    m_filePath = QFileInfo(path).absoluteFilePath();
    emit filePathChanged();
    const QString err = saveFile();
    emit dirtyChanged();
    return err;
}

void AppController::loadSample()
{
    m_autoTimer.stop();
    m_filePath.clear();
    m_sourceText = sampleSource();
    m_savedText = m_sourceText;
    emit filePathChanged();
    emit sourceTextChanged();
    emit dirtyChanged();
    emit externalTextLoaded(m_sourceText);
    setStatus(QStringLiteral("已载入示例"));
    scheduleAutoPreview();
}

ConversionOptions AppController::optionsSnapshot() const
{
    return m_options;
}

void AppController::convertNow()
{
    if (m_sourceText.trimmed().isEmpty()) {
        setStatus(QStringLiteral("源码为空，请输入或打开 LaTeX 内容"), false);
        return;
    }
    m_autoTimer.stop();
    ++m_runId;
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(1500);
    }

    QString commandError;
    if (!BackendCatalog::backendAvailable(m_options.engineIndex, m_options.customCommand)
        && m_options.engineIndex != CustomEngine) {
        m_logText.clear();
        appendLog(backendStatus() + QLatin1Char('\n'));
        setStatus(backendStatus(), false);
        emit conversionFinished(false, QString());
        return;
    }

    if (m_activeJobDir.isEmpty() || !QDir(m_activeJobDir).exists()) {
        m_activeJobDir = m_sessionDir.path();
    }
    QString jobDirPath = QDir(m_sessionDir.path()).filePath(QStringLiteral("job-%1").arg(m_runId));
    QDir jobDir(jobDirPath);
    if (!jobDir.mkpath(QStringLiteral("."))) {
        setStatus(QStringLiteral("无法创建临时工作目录"), false);
        emit conversionFinished(false, QString());
        return;
    }

    const QString inputFile = jobDir.filePath(QStringLiteral("input.tex"));
    const QString outputFile = jobDir.filePath(QStringLiteral("preview.html"));
    {
        QSaveFile input(inputFile);
        if (!input.open(QIODevice::WriteOnly) || input.write(m_sourceText.toUtf8()) != m_sourceText.toUtf8().size()
            || !input.commit()) {
            setStatus(QStringLiteral("写入临时 LaTeX 文件失败"), false);
            emit conversionFinished(false, QString());
            return;
        }
    }

    if (m_options.engineIndex == PandocEngine && m_options.mathIndex == LocalMathJax) {
        const QString mathDir = jobDir.filePath(QStringLiteral("mathjax"));
        QDir().mkpath(mathDir);
        QFile resource(QStringLiteral(":/web/mathjax/tex-svg.js"));
        QSaveFile asset(mathDir + QStringLiteral("/tex-svg.js"));
        if (!resource.open(QIODevice::ReadOnly) || !asset.open(QIODevice::WriteOnly)
            || asset.write(resource.readAll()) != resource.size() || !asset.commit()) {
            setStatus(QStringLiteral("准备本地 MathJax 预览资源失败"), false);
            emit conversionFinished(false, QString());
            return;
        }
    }

    const QString sourceDir = m_filePath.isEmpty() ? QString() : QFileInfo(m_filePath).absolutePath();
    const CommandSpec spec = BackendCatalog::buildCommand(
        m_options, inputFile, outputFile, jobDirPath, sourceDir, &commandError);
    if (spec.program.isEmpty() || !commandError.isEmpty()) {
        setStatus(commandError.isEmpty() ? QStringLiteral("转换命令无效") : commandError, false);
        emit conversionFinished(false, QString());
        return;
    }

    m_logText.clear();
    appendLog(QStringLiteral("$ %1\n\n").arg(spec.displayCommand));
    m_activeJobDir = jobDirPath;
    m_currentHtmlFileName = QFileInfo(spec.expectedHtmlFile).fileName();
    m_currentJobToken = QStringLiteral("j") + QUuid::createUuid().toRfc4122().toHex().left(10);
    PreviewServer::instance()->registerRoot(m_currentJobToken, jobDirPath);
    setBusy(true);
    setStatus(QStringLiteral("正在转换…"));
    m_elapsedTimer.start();

    m_process->setWorkingDirectory(jobDirPath);
    m_process->start(spec.program, spec.arguments, QIODevice::ReadOnly);
    m_timeoutTimer.start();
}

void AppController::handleProcessFinished(int runId, int exitCode, QProcess::ExitStatus exitStatus)
{
    if (runId != m_runId || !m_busy) {
        return;
    }
    m_timeoutTimer.stop();
    appendLog(QString::fromUtf8(m_process->readAllStandardOutput()));
    appendLog(QString::fromUtf8(m_process->readAllStandardError()));

    const QString htmlPath = QDir(m_activeJobDir).filePath(m_currentHtmlFileName);

    const bool ok = exitStatus == QProcess::NormalExit && exitCode == 0
        && QFileInfo::exists(htmlPath) && QFileInfo(htmlPath).size() > 0;

    appendLog(QStringLiteral("\n[退出码] %1\n").arg(exitCode));
    setBusy(false);
    if (!ok) {
        m_pendingExportPath.clear();
        setStatus(QStringLiteral("转换失败（退出码 %1），请查看转换日志").arg(exitCode), false);
        emit conversionFinished(false, QString());
        return;
    }

    QFile htmlFile(htmlPath);
    if (!htmlFile.open(QIODevice::ReadOnly)) {
        setStatus(QStringLiteral("生成的 HTML 文件无法读取"), false);
        emit conversionFinished(false, QString());
        return;
    }
    QString html = QString::fromUtf8(htmlFile.readAll());
    htmlFile.close();
    QString cssWarning;
    html = HtmlPackager::prepareForPreview(html, m_options, &cssWarning);
    if (!cssWarning.isEmpty()) {
        appendLog(cssWarning + QLatin1Char('\n'));
    }
    QSaveFile out(htmlPath);
    if (out.open(QIODevice::WriteOnly)) {
        out.write(html.toUtf8());
        out.commit();
    }

    m_lastHtmlPath = htmlPath;
    ++m_previewRevision;
    m_previewUrl = PreviewServer::instance()->urlFor(m_currentJobToken, m_currentHtmlFileName);
    emit previewUrlChanged();

    const double seconds = m_elapsedTimer.elapsed() / 1000.0;
    setStatus(QStringLiteral("转换完成，用时 %1 秒").arg(seconds, 0, 'f', 2), true);
    emit conversionFinished(true, m_lastHtmlPath);

    if (!m_pendingExportPath.isEmpty()) {
        const QString target = m_pendingExportPath;
        m_pendingExportPath.clear();
        QString error;
        const bool exported = exportToPath(target, &error);
        const QString msg = exported ? QStringLiteral("已导出：%1").arg(target)
                                     : error;
        setStatus(exported ? msg : QStringLiteral("导出失败：%1").arg(error), exported);
        emit exportCompleted(exported, msg);
    }

    QDir sessionRoot(m_sessionDir.path());
    QStringList dirs = sessionRoot.entryList(QStringList() << QStringLiteral("job-*"), QDir::Dirs, QDir::Name);
    while (dirs.size() > 3) {
        const QString oldest = sessionRoot.filePath(dirs.takeFirst());
        QDir(oldest).removeRecursively();
    }
}

void AppController::cancelConversion()
{
    m_autoTimer.stop();
    m_timeoutTimer.stop();
    m_pendingExportPath.clear();
    if (m_process->state() != QProcess::NotRunning) {
        ++m_runId;
        m_process->kill();
        m_process->waitForFinished(1500);
    }
    if (m_busy) {
        setBusy(false);
        appendLog(QStringLiteral("\n[已停止] 用户取消了本次转换。\n"));
        setStatus(QStringLiteral("已停止转换"), false);
        emit conversionFinished(false, QString());
    }
}

void AppController::requestExport(const QUrl &targetUrl)
{
    QString path = localPathFromUrl(targetUrl);
    if (path.isEmpty()) {
        emit exportCompleted(false, QStringLiteral("导出路径无效"));
        return;
    }
    if (!path.endsWith(QStringLiteral(".html"), Qt::CaseInsensitive)
        && !path.endsWith(QStringLiteral(".htm"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".html");
    }
    m_pendingExportPath = path;
    convertNow();
}

bool AppController::exportToPath(const QString &path, QString *error)
{
    if (m_lastHtmlPath.isEmpty() || !QFileInfo::exists(m_lastHtmlPath)) {
        if (error) {
            *error = QStringLiteral("还没有可导出的预览结果");
        }
        return false;
    }
    return HtmlPackager::exportHtml(m_lastHtmlPath, path, m_options.singleFileExport, error);
}

void AppController::refreshPreview()
{
    if (m_lastHtmlPath.isEmpty()) {
        convertNow();
        return;
    }
    emit reloadPreviewRequested();
}

void AppController::openInBrowser()
{
    if (!m_previewUrl.isEmpty()) {
        QDesktopServices::openUrl(m_previewUrl);
    } else if (m_lastHtmlPath.isEmpty() == false) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_lastHtmlPath));
    }
}

void AppController::zoomIn()
{
    const double next = qMin(2.5, m_zoomFactor + 0.1);
    if (qAbs(next - m_zoomFactor) > 0.001) {
        m_zoomFactor = next;
        emit zoomFactorChanged();
    }
}

void AppController::zoomOut()
{
    const double next = qMax(0.5, m_zoomFactor - 0.1);
    if (qAbs(next - m_zoomFactor) > 0.001) {
        m_zoomFactor = next;
        emit zoomFactorChanged();
    }
}

void AppController::resetZoom()
{
    if (qAbs(m_zoomFactor - 1.0) > 0.001) {
        m_zoomFactor = 1.0;
        emit zoomFactorChanged();
    }
}

void AppController::setMessage(const QString &text, bool ok)
{
    setStatus(text, ok);
}

QString AppController::replaceRange(int start, int length, const QString &replacement)
{
    if (start < 0 || start > m_sourceText.size() || length < 0 || start + length > m_sourceText.size()) {
        return QStringLiteral("替换范围超出文本长度");
    }
    QString next = m_sourceText;
    next.replace(start, length, replacement);
    setSourceText(next);
    return QString();
}

QString AppController::bundledLicenseText(const QString &key) const
{
    static const QHash<QString, QString> paths = {
        {QStringLiteral("notices"), QStringLiteral(":/licenses/THIRD_PARTY_NOTICES.md")},
        {QStringLiteral("gpl3"), QStringLiteral(":/licenses/GPL-3.0-only.txt")},
        {QStringLiteral("lgpl3"), QStringLiteral(":/licenses/LGPL-3.0-only.txt")},
        {QStringLiteral("gpl2"), QStringLiteral(":/licenses/GPL-2.0.txt")},
        {QStringLiteral("apache2"), QStringLiteral(":/licenses/Apache-2.0.txt")},
    };
    const auto it = paths.constFind(key);
    if (it == paths.constEnd()) {
        return QString();
    }
    QFile file(it.value());
    if (!file.open(QIODevice::ReadOnly)) {
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

} // namespace l2h
