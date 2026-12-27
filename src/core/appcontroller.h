// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "conversionoptions.h"

#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>

namespace l2h {

class AppController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString sourceText READ sourceText WRITE setSourceText NOTIFY sourceTextChanged)
    Q_PROPERTY(QString filePath READ filePath NOTIFY filePathChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)
    Q_PROPERTY(QString documentTitle READ documentTitle NOTIFY dirtyChanged)
    Q_PROPERTY(int engineIndex READ engineIndex WRITE setEngineIndex NOTIFY engineIndexChanged)
    Q_PROPERTY(int mathIndex READ mathIndex WRITE setMathIndex NOTIFY mathIndexChanged)
    Q_PROPERTY(int styleIndex READ styleIndex WRITE setStyleIndex NOTIFY styleIndexChanged)
    Q_PROPERTY(bool autoPreview READ autoPreview WRITE setAutoPreview NOTIFY autoPreviewChanged)
    Q_PROPERTY(bool singleFileExport READ singleFileExport WRITE setSingleFileExport NOTIFY singleFileExportChanged)
    Q_PROPERTY(QString customCommand READ customCommand WRITE setCustomCommand NOTIFY customCommandChanged)
    Q_PROPERTY(QString customCssPath READ customCssPath WRITE setCustomCssPath NOTIFY customCssPathChanged)
    Q_PROPERTY(QString backendStatus READ backendStatus NOTIFY backendStatusChanged)
    Q_PROPERTY(bool backendAvailable READ backendAvailable NOTIFY backendStatusChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(bool statusOk READ statusOk NOTIFY statusTextChanged)
    Q_PROPERTY(QString logText READ logText NOTIFY logTextChanged)
    Q_PROPERTY(QUrl previewUrl READ previewUrl NOTIFY previewUrlChanged)
    Q_PROPERTY(double zoomFactor READ zoomFactor NOTIFY zoomFactorChanged)
    Q_PROPERTY(int cursorLine READ cursorLine WRITE setCursorLine NOTIFY cursorLineChanged)
    Q_PROPERTY(int lineCount READ lineCount NOTIFY sourceTextChanged)

public:
    explicit AppController(QObject *parent = nullptr);
    ~AppController() override;

    QString sourceText() const { return m_sourceText; }
    void setSourceText(const QString &text);

    QString filePath() const { return m_filePath; }
    bool dirty() const { return m_sourceText != m_savedText; }
    QString documentTitle() const;

    int engineIndex() const { return m_options.engineIndex; }
    void setEngineIndex(int value);
    int mathIndex() const { return m_options.mathIndex; }
    void setMathIndex(int value);
    int styleIndex() const { return m_options.styleIndex; }
    void setStyleIndex(int value);
    bool autoPreview() const { return m_options.autoPreview; }
    void setAutoPreview(bool value);
    bool singleFileExport() const { return m_options.singleFileExport; }
    void setSingleFileExport(bool value);
    QString customCommand() const { return m_options.customCommand; }
    void setCustomCommand(const QString &value);
    QString customCssPath() const { return m_options.customCssPath; }
    void setCustomCssPath(const QString &value);

    QString backendStatus() const;
    bool backendAvailable() const;
    bool busy() const { return m_busy; }
    QString statusText() const { return m_statusText; }
    bool statusOk() const { return m_statusOk; }
    QString logText() const { return m_logText; }
    QUrl previewUrl() const { return m_previewUrl; }
    double zoomFactor() const { return m_zoomFactor; }
    int cursorLine() const { return m_cursorLine; }
    void setCursorLine(int line);
    int lineCount() const { return m_sourceText.count(QLatin1Char('\n')) + 1; }

    QString lastHtmlPath() const { return m_lastHtmlPath; }

    static QString sampleSource();
    static QString localPathFromUrl(const QUrl &url);

    Q_INVOKABLE QString openFile(const QUrl &url);
    Q_INVOKABLE QString openFilePath(const QString &path);
    Q_INVOKABLE QString saveFile();
    Q_INVOKABLE QString saveFileAs(const QUrl &url);
    Q_INVOKABLE void loadSample();
    Q_INVOKABLE void convertNow();
    Q_INVOKABLE void cancelConversion();
    Q_INVOKABLE void requestExport(const QUrl &targetUrl);
    Q_INVOKABLE void refreshPreview();
    Q_INVOKABLE void openInBrowser();
    Q_INVOKABLE void zoomIn();
    Q_INVOKABLE void zoomOut();
    Q_INVOKABLE void resetZoom();
    Q_INVOKABLE QString replaceRange(int start, int length, const QString &replacement);
    Q_INVOKABLE QString bundledLicenseText(const QString &key) const;
    void setMessage(const QString &text, bool ok = true);

signals:
    void sourceTextChanged();
    void filePathChanged();
    void dirtyChanged();
    void engineIndexChanged();
    void mathIndexChanged();
    void styleIndexChanged();
    void autoPreviewChanged();
    void singleFileExportChanged();
    void customCommandChanged();
    void customCssPathChanged();
    void backendStatusChanged();
    void busyChanged();
    void statusTextChanged();
    void logTextChanged();
    void previewUrlChanged();
    void reloadPreviewRequested();
    void zoomFactorChanged();
    void cursorLineChanged();
    void conversionFinished(bool ok, const QString &htmlPath);
    void exportCompleted(bool ok, const QString &message);
    void fileSaved(const QString &path);
    void externalTextLoaded(const QString &text);

private:
    void loadSettings();
    void saveSettings() const;
    void scheduleAutoPreview();
    void setBusy(bool busy);
    void setStatus(const QString &text, bool ok = true);
    void appendLog(const QString &chunk);
    void handleProcessFinished(int runId, int exitCode, QProcess::ExitStatus exitStatus);
    bool exportToPath(const QString &path, QString *error);
    ConversionOptions optionsSnapshot() const;

    ConversionOptions m_options;
    QString m_sourceText;
    QString m_savedText;
    QString m_filePath;
    QString m_lastHtmlPath;
    QString m_statusText = QStringLiteral("就绪");
    QString m_logText;
    bool m_statusOk = true;
    bool m_busy = false;
    int m_runId = 0;
    int m_cursorLine = 1;
    double m_zoomFactor = 1.0;
    QUrl m_previewUrl;
    QString m_pendingExportPath;

    QProcess *m_process = nullptr;
    QTimer m_autoTimer;
    QTimer m_timeoutTimer;
    QElapsedTimer m_elapsedTimer;
    QTemporaryDir m_sessionDir;
    QString m_activeJobDir;
    QString m_currentHtmlFileName;
    QString m_currentJobToken;
    int m_previewRevision = 0;
};

} // namespace l2h
