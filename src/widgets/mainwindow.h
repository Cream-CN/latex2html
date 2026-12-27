// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QMainWindow>

namespace l2h {
class AppController;
}
class QWebEngineView;

class CodeEditor;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSplitter;
class QStackedWidget;
class QWidget;
class QWebEngineView;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void startSelfTest(const QString &screenshotPath);
    void openInitialFile(const QString &path);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void buildUi();
    QWidget *buildGuideCard(const QString &title, const QString &body);
    QWidget *buildLeftPanel();
    QWidget *buildCenterPanel();
    QWidget *buildRightPanel();
    void applyStyle();
    void connectController();

    bool confirmDiscardChanges();
    QString runSave(bool forceDialog);
    void showErrorMessage(const QString &title, const QString &message);
    void onOpenClicked();
    void onSaveAsClicked();
    void onExportClicked();
    void showHelpDialog();
    void showAboutDialog();
    void insertSnippet(int index);
    bool findNext();
    void replaceOne();
    void replaceAllOccurrences();
    void setRightTab(bool preview);

    l2h::AppController *m_controller = nullptr;
    CodeEditor *m_editor = nullptr;
    QWebEngineView *m_webView = nullptr;
    QPlainTextEdit *m_logView = nullptr;
    QStackedWidget *m_rightStack = nullptr;
    QSplitter *m_splitter = nullptr;

    QPushButton *m_previewTabBtn = nullptr;
    QPushButton *m_logTabBtn = nullptr;
    QPushButton *m_convertBtn = nullptr;
    QPushButton *m_stopBtn = nullptr;
    QPushButton *m_exportBtn = nullptr;
    QPushButton *m_findBarToggle = nullptr;

    QComboBox *m_engineCombo = nullptr;
    QComboBox *m_mathCombo = nullptr;
    QComboBox *m_styleCombo = nullptr;
    QCheckBox *m_autoCheck = nullptr;
    QCheckBox *m_singleFileCheck = nullptr;
    QLineEdit *m_customCmdEdit = nullptr;
    QLineEdit *m_cssPathEdit = nullptr;
    QWidget *m_customCmdWidget = nullptr;
    QLabel *m_backendStatusLabel = nullptr;
    QLabel *m_docTitleLabel = nullptr;
    QLabel *m_cursorPosLabel = nullptr;
    QLabel *m_zoomLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QWidget *m_findBar = nullptr;
    QLineEdit *m_findEdit = nullptr;
    QLineEdit *m_replaceEdit = nullptr;

    bool m_selfTest = false;
};
