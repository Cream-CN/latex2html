// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#include "mainwindow.h"

#include "appcontroller.h"
#include "codeeditor.h"
#include "app_labels.h"

#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QScrollBar>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyle>
#include <QTextBrowser>
#include <QTextCursor>
#include <QVBoxLayout>
#include <QWebEnginePage>
#include <QWebEngineSettings>
#include <QWebEngineView>

namespace {

class PreviewPage : public QWebEnginePage
{
public:
    using QWebEnginePage::QWebEnginePage;

protected:
    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel level,
                                  const QString &message,
                                  int lineNumber,
                                  const QString &sourceID) override
    {
        if (level != InfoMessageLevel) {
            fprintf(stderr, "[页面脚本] %s:%d %s\n", qPrintable(sourceID), lineNumber, qPrintable(message));
        }
    }

    bool acceptNavigationRequest(const QUrl &url,
                                 NavigationType type,
                                 bool isMainFrame) override
    {
        if (type == NavigationTypeLinkClicked
            && (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https"))) {
            QDesktopServices::openUrl(url);
            return false;
        }
        return QWebEnginePage::acceptNavigationRequest(url, type, isMainFrame);
    }
};

QLabel *makeBodyLabel(const QString &text, bool wrap = true)
{
    QLabel *label = new QLabel(text);
    label->setWordWrap(wrap);
    label->setStyleSheet(QStringLiteral("color: #1f2328; background: transparent;"));
    return label;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_controller(new l2h::AppController(this))
{
    setWindowTitle(l2h::ui::AppTitle);
    resize(1440, 900);
    setMinimumSize(1080, 680);
    buildUi();
    applyStyle();
    connectController();

    m_webView->setPage(new PreviewPage(m_webView));
    m_webView->settings()->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, true);
    m_webView->settings()->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls, true);

    m_controller->loadSample();
    m_statusLabel->setText(m_controller->statusText());
    m_docTitleLabel->setText(m_controller->documentTitle());
}

void MainWindow::openInitialFile(const QString &path)
{
    const QString err = m_controller->openFilePath(path);
    if (!err.isEmpty()) {
        showErrorMessage(QStringLiteral("无法打开文件"), err);
    }
}

MainWindow::~MainWindow() = default;

QWidget *MainWindow::buildGuideCard(const QString &title, const QString &body)
{
    QFrame *card = new QFrame;
    card->setObjectName(QStringLiteral("guideCard"));
    card->setFixedHeight(64);
    QVBoxLayout *layout = new QVBoxLayout(card);
    layout->setContentsMargins(12, 6, 12, 6);
    layout->setSpacing(2);
    QLabel *titleLabel = new QLabel(title);
    titleLabel->setStyleSheet(QStringLiteral("font-weight: 700; font-size: 13px; color: #1f2328;"));
    QLabel *bodyLabel = new QLabel(body);
    bodyLabel->setWordWrap(true);
    bodyLabel->setStyleSheet(QStringLiteral("font-size: 12px; color: #57606a;"));
    layout->addWidget(titleLabel);
    layout->addWidget(bodyLabel);
    return card;
}

QWidget *MainWindow::buildLeftPanel()
{
    QWidget *panel = new QWidget;
    panel->setObjectName(QStringLiteral("panel"));
    panel->setMinimumWidth(280);
    panel->setMaximumWidth(380);
    QVBoxLayout *outer = new QVBoxLayout(panel);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    QWidget *header = new QWidget;
    header->setFixedHeight(44);
    QHBoxLayout *hl = new QHBoxLayout(header);
    hl->setContentsMargins(14, 8, 14, 6);
    QLabel *title = new QLabel(l2h::ui::PanelWhat);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    hl->addWidget(title);
    hl->addStretch();
    outer->addWidget(header);

    QScrollArea *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    QWidget *body = new QWidget;
    QVBoxLayout *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(12, 8, 12, 8);
    bodyLayout->setSpacing(10);

    QGroupBox *inputGroup = new QGroupBox(QStringLiteral("输入来源"));
    QVBoxLayout *inputLayout = new QVBoxLayout(inputGroup);
    inputLayout->setSpacing(8);
    QLabel *fileHint = makeBodyLabel(
        QStringLiteral("文件标题和当前修改状态显示在中间上方。"), true);
    fileHint->setStyleSheet(QStringLiteral("color: #57606a; font-size: 12px;"));
    inputLayout->addWidget(fileHint);
    QHBoxLayout *inputBtns = new QHBoxLayout;
    QPushButton *openBtn = new QPushButton(QStringLiteral("选择 .tex 文件"));
    QPushButton *sampleBtn = new QPushButton(QStringLiteral("载入示例"));
    inputBtns->addWidget(openBtn);
    inputBtns->addWidget(sampleBtn);
    inputLayout->addLayout(inputBtns);
    bodyLayout->addWidget(inputGroup);

    QGroupBox *settingsGroup = new QGroupBox(QStringLiteral("转换设置"));
    QFormLayout *form = new QFormLayout(settingsGroup);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFormAlignment(Qt::AlignLeft | Qt::AlignTop);
    form->setHorizontalSpacing(8);
    form->setVerticalSpacing(8);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    auto setupCombo = [](QComboBox *combo) {
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(10);
        combo->setMinimumWidth(0);
        combo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    };
    m_engineCombo = new QComboBox;
    setupCombo(m_engineCombo);
    m_engineCombo->addItems(l2h::ui::EngineNames);
    m_engineCombo->setObjectName(QStringLiteral("engineCombo"));
    form->addRow(QStringLiteral("转换工具"), m_engineCombo);

    m_backendStatusLabel = makeBodyLabel(m_controller->backendStatus());
    m_backendStatusLabel->setStyleSheet(QStringLiteral("color: #1a7f37; font-size: 12px;"));
    form->addRow(m_backendStatusLabel);

    m_customCmdWidget = new QWidget;
    QVBoxLayout *customLayout = new QVBoxLayout(m_customCmdWidget);
    customLayout->setContentsMargins(0, 0, 0, 0);
    customLayout->setSpacing(4);
    m_customCmdEdit = new QLineEdit;
    m_customCmdEdit->setPlaceholderText(QStringLiteral("pandoc {input} -t html5 -s -o {output}"));
    customLayout->addWidget(m_customCmdEdit);
    QLabel *customHint = new QLabel(QStringLiteral("可用占位符：{input}、{output}、{workdir}"));
    customHint->setStyleSheet(QStringLiteral("color: #57606a; font-size: 12px;"));
    customHint->setWordWrap(true);
    customLayout->addWidget(customHint);
    form->addRow(m_customCmdWidget);
    m_customCmdWidget->setVisible(false);

    m_mathCombo = new QComboBox;
    setupCombo(m_mathCombo);
    m_mathCombo->addItems(l2h::ui::MathNames);
    m_mathCombo->setObjectName(QStringLiteral("mathCombo"));
    form->addRow(QStringLiteral("公式显示"), m_mathCombo);

    m_styleCombo = new QComboBox;
    setupCombo(m_styleCombo);
    m_styleCombo->addItems(l2h::ui::StyleNames);
    m_styleCombo->setObjectName(QStringLiteral("styleCombo"));
    form->addRow(QStringLiteral("页面样式"), m_styleCombo);

    QWidget *cssRow = new QWidget;
    QHBoxLayout *cssLayout = new QHBoxLayout(cssRow);
    cssLayout->setContentsMargins(0, 0, 0, 0);
    cssLayout->setSpacing(4);
    m_cssPathEdit = new QLineEdit;
    m_cssPathEdit->setReadOnly(true);
    m_cssPathEdit->setPlaceholderText(QStringLiteral("未选择"));
    QPushButton *chooseCssBtn = new QPushButton(QStringLiteral("选择"));
    QPushButton *clearCssBtn = new QPushButton(QStringLiteral("清除"));
    chooseCssBtn->setMinimumWidth(0);
    clearCssBtn->setMinimumWidth(0);
    chooseCssBtn->setMaximumWidth(52);
    clearCssBtn->setMaximumWidth(52);
    m_cssPathEdit->setMinimumWidth(0);
    cssLayout->addWidget(m_cssPathEdit, 1);
    cssLayout->addWidget(chooseCssBtn);
    cssLayout->addWidget(clearCssBtn);
    form->addRow(QStringLiteral("自定义 CSS"), cssRow);

    m_autoCheck = new QCheckBox(QStringLiteral("停止输入 1 秒后自动转换"));
    m_autoCheck->setChecked(m_controller->autoPreview());
    form->addRow(m_autoCheck);
    m_singleFileCheck = new QCheckBox(QStringLiteral("导出为单个 HTML 文件"));
    m_singleFileCheck->setToolTip(QStringLiteral("内嵌本地脚本、样式和图片，方便拷到别的电脑打开"));
    m_singleFileCheck->setChecked(m_controller->singleFileExport());
    form->addRow(m_singleFileCheck);

    bodyLayout->addWidget(settingsGroup);
    bodyLayout->addStretch();
    scroll->setWidget(body);
    outer->addWidget(scroll, 1);

    QWidget *actions = new QWidget;
    QVBoxLayout *actLayout = new QVBoxLayout(actions);
    actLayout->setContentsMargins(12, 8, 12, 12);
    actLayout->setSpacing(8);
    m_convertBtn = new QPushButton(l2h::ui::ConvertPreview);
    m_convertBtn->setObjectName(QStringLiteral("btnConvert"));
    m_convertBtn->setProperty("primary", true);
    m_convertBtn->setMinimumHeight(36);
    QHBoxLayout *actRow = new QHBoxLayout;
    m_stopBtn = new QPushButton(l2h::ui::Stop);
    m_exportBtn = new QPushButton(l2h::ui::ExportHtml);
    m_stopBtn->setEnabled(false);
    actRow->addWidget(m_stopBtn);
    actRow->addWidget(m_exportBtn, 1);
    actLayout->addWidget(m_convertBtn);
    actLayout->addLayout(actRow);
    outer->addWidget(actions);

    connect(openBtn, &QPushButton::clicked, this, &MainWindow::onOpenClicked);
    connect(sampleBtn, &QPushButton::clicked, this, [this]() {
        if (confirmDiscardChanges()) {
            m_controller->loadSample();
        }
    });
    connect(chooseCssBtn, &QPushButton::clicked, this, [this]() {
        const QString path = QFileDialog::getOpenFileName(
            this, QStringLiteral("选择 CSS 文件"), QString(), QStringLiteral("CSS 文件 (*.css);;所有文件 (*)"));
        if (!path.isEmpty()) {
            m_controller->setCustomCssPath(path);
        }
    });
    connect(clearCssBtn, &QPushButton::clicked, this, [this]() {
        m_controller->setCustomCssPath(QString());
    });
    connect(m_engineCombo, &QComboBox::currentIndexChanged, m_controller, &l2h::AppController::setEngineIndex);
    connect(m_mathCombo, &QComboBox::currentIndexChanged, m_controller, &l2h::AppController::setMathIndex);
    connect(m_styleCombo, &QComboBox::currentIndexChanged, m_controller, &l2h::AppController::setStyleIndex);
    connect(m_autoCheck, &QCheckBox::toggled, m_controller, &l2h::AppController::setAutoPreview);
    connect(m_singleFileCheck, &QCheckBox::toggled, m_controller, &l2h::AppController::setSingleFileExport);
    connect(m_customCmdEdit, &QLineEdit::textEdited, m_controller, &l2h::AppController::setCustomCommand);
    connect(m_convertBtn, &QPushButton::clicked, m_controller, &l2h::AppController::convertNow);
    connect(m_stopBtn, &QPushButton::clicked, m_controller, &l2h::AppController::cancelConversion);
    connect(m_exportBtn, &QPushButton::clicked, this, &MainWindow::onExportClicked);

    return panel;
}

QWidget *MainWindow::buildCenterPanel()
{
    QWidget *panel = new QWidget;
    panel->setObjectName(QStringLiteral("panel"));
    panel->setMinimumWidth(320);
    QVBoxLayout *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    QWidget *header = new QWidget;
    header->setFixedHeight(44);
    QHBoxLayout *hl = new QHBoxLayout(header);
    hl->setContentsMargins(12, 8, 12, 4);
    QLabel *title = new QLabel(l2h::ui::PanelEdit);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    m_docTitleLabel = new QLabel;
    m_docTitleLabel->setStyleSheet(QStringLiteral("color: #57606a; font-size: 12px;"));
    hl->addWidget(title);
    hl->addSpacing(10);
    hl->addWidget(m_docTitleLabel, 1);
    layout->addWidget(header);

    QWidget *toolbar = new QWidget;
    QHBoxLayout *tl = new QHBoxLayout(toolbar);
    tl->setContentsMargins(10, 4, 10, 6);
    tl->setSpacing(6);
    QPushButton *undoBtn = new QPushButton(QStringLiteral("撤销"));
    QPushButton *redoBtn = new QPushButton(QStringLiteral("重做"));
    QPushButton *insertBtn = new QPushButton(QStringLiteral("插入"));
    m_findBarToggle = new QPushButton(QStringLiteral("查找替换"));
    m_findBarToggle->setCheckable(true);
    tl->addWidget(undoBtn);
    tl->addWidget(redoBtn);
    tl->addWidget(insertBtn);
    tl->addStretch();
    tl->addWidget(m_findBarToggle);
    layout->addWidget(toolbar);

    QMenu *insertMenu = new QMenu(insertBtn);
    for (int i = 0; i < l2h::ui::SnippetNames.size(); ++i) {
        QAction *action = insertMenu->addAction(l2h::ui::SnippetNames.at(i));
        action->setData(i);
        connect(action, &QAction::triggered, this, [this, i]() { insertSnippet(i); });
    }
    insertBtn->setMenu(insertMenu);

    m_findBar = new QWidget;
    m_findBar->setObjectName(QStringLiteral("findBar"));
    QGridLayout *grid = new QGridLayout(m_findBar);
    grid->setContentsMargins(10, 4, 10, 8);
    grid->setHorizontalSpacing(6);
    grid->setVerticalSpacing(4);
    m_findEdit = new QLineEdit;
    m_findEdit->setPlaceholderText(QStringLiteral("查找"));
    m_replaceEdit = new QLineEdit;
    m_replaceEdit->setPlaceholderText(QStringLiteral("替换为"));
    QPushButton *nextBtn = new QPushButton(QStringLiteral("下一个"));
    QPushButton *replaceBtn = new QPushButton(QStringLiteral("替换"));
    QPushButton *replaceAllBtn = new QPushButton(QStringLiteral("全部替换"));
    QPushButton *closeFindBtn = new QPushButton(QStringLiteral("关闭"));
    grid->addWidget(new QLabel(QStringLiteral("查找")), 0, 0);
    grid->addWidget(m_findEdit, 0, 1);
    grid->addWidget(nextBtn, 0, 2);
    grid->addWidget(closeFindBtn, 0, 3);
    grid->addWidget(new QLabel(QStringLiteral("替换为")), 1, 0);
    grid->addWidget(m_replaceEdit, 1, 1);
    grid->addWidget(replaceBtn, 1, 2);
    grid->addWidget(replaceAllBtn, 1, 3);
    m_findBar->setVisible(false);
    layout->addWidget(m_findBar);

    m_editor = new CodeEditor;
    m_editor->setObjectName(QStringLiteral("sourceEditor"));
    m_editor->setFont(QFont(QStringLiteral("Noto Sans Mono CJK SC"), 10));
    m_editor->setStyleSheet(QStringLiteral(
        "QPlainTextEdit { border: none; background: #ffffff; color: #1f2328; selection-background-color: #b6d7ff; }"));
    layout->addWidget(m_editor, 1);

    QWidget *footer = new QWidget;
    footer->setFixedHeight(28);
    QHBoxLayout *fl = new QHBoxLayout(footer);
    fl->setContentsMargins(10, 2, 10, 4);
    m_cursorPosLabel = new QLabel(QStringLiteral("第 1 行，共 1 行"));
    m_cursorPosLabel->setStyleSheet(QStringLiteral("color: #57606a; font-size: 12px;"));
    QLabel *encodingLabel = new QLabel(QStringLiteral("UTF-8"));
    encodingLabel->setStyleSheet(QStringLiteral("color: #57606a; font-size: 12px;"));
    fl->addWidget(m_cursorPosLabel);
    fl->addStretch();
    fl->addWidget(encodingLabel);
    layout->addWidget(footer);

    connect(undoBtn, &QPushButton::clicked, m_editor, &QPlainTextEdit::undo);
    connect(redoBtn, &QPushButton::clicked, m_editor, &QPlainTextEdit::redo);
    connect(m_findBarToggle, &QPushButton::toggled, m_findBar, &QWidget::setVisible);
    connect(m_findBarToggle, &QPushButton::toggled, this, [this](bool on) {
        if (on) {
            m_findEdit->setFocus();
            m_findEdit->selectAll();
        }
    });
    connect(nextBtn, &QPushButton::clicked, this, [this]() { findNext(); });
    connect(m_findEdit, &QLineEdit::returnPressed, this, [this]() { findNext(); });
    connect(replaceBtn, &QPushButton::clicked, this, &MainWindow::replaceOne);
    connect(replaceAllBtn, &QPushButton::clicked, this, &MainWindow::replaceAllOccurrences);
    connect(closeFindBtn, &QPushButton::clicked, this, [this]() {
        m_findBarToggle->setChecked(false);
        m_editor->setFocus();
    });

    return panel;
}

QWidget *MainWindow::buildRightPanel()
{
    QWidget *panel = new QWidget;
    panel->setObjectName(QStringLiteral("panel"));
    panel->setMinimumWidth(360);
    QVBoxLayout *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    QWidget *header = new QWidget;
    header->setFixedHeight(44);
    QHBoxLayout *hl = new QHBoxLayout(header);
    hl->setContentsMargins(12, 8, 12, 4);
    QLabel *title = new QLabel(l2h::ui::PanelDo);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    m_previewTabBtn = new QPushButton(l2h::ui::PreviewTab);
    m_logTabBtn = new QPushButton(l2h::ui::LogTab);
    m_previewTabBtn->setCheckable(true);
    m_logTabBtn->setCheckable(true);
    m_previewTabBtn->setChecked(true);
    hl->addWidget(title);
    hl->addStretch();
    hl->addWidget(m_previewTabBtn);
    hl->addWidget(m_logTabBtn);
    layout->addWidget(header);

    QWidget *toolbar = new QWidget;
    QHBoxLayout *tl = new QHBoxLayout(toolbar);
    tl->setContentsMargins(10, 4, 10, 6);
    tl->setSpacing(6);
    QPushButton *zoomOutBtn = new QPushButton(QStringLiteral("缩小"));
    QPushButton *zoomInBtn = new QPushButton(QStringLiteral("放大"));
    m_zoomLabel = new QLabel(QStringLiteral("100%"));
    m_zoomLabel->setMinimumWidth(40);
    m_zoomLabel->setAlignment(Qt::AlignCenter);
    m_zoomLabel->setStyleSheet(QStringLiteral("color: #57606a; font-size: 12px;"));
    QPushButton *reloadBtn = new QPushButton(l2h::ui::ReloadPreview);
    QPushButton *browserBtn = new QPushButton(l2h::ui::OpenBrowser);
    tl->addWidget(zoomOutBtn);
    tl->addWidget(zoomInBtn);
    tl->addWidget(m_zoomLabel);
    tl->addWidget(reloadBtn);
    tl->addWidget(browserBtn);
    tl->addStretch();
    layout->addWidget(toolbar);

    m_rightStack = new QStackedWidget;
    m_webView = new QWebEngineView;
    m_webView->setObjectName(QStringLiteral("webPreview"));
    m_logView = new QPlainTextEdit;
    m_logView->setReadOnly(true);
    m_logView->setObjectName(QStringLiteral("logView"));
    m_logView->setFont(QFont(QStringLiteral("DejaVu Sans Mono"), 10));
    m_logView->setStyleSheet(QStringLiteral(
        "QPlainTextEdit { border: none; background: #fbfcfd; color: #1f2328; }"));
    m_rightStack->addWidget(m_webView);
    m_rightStack->addWidget(m_logView);
    layout->addWidget(m_rightStack, 1);

    connect(m_previewTabBtn, &QPushButton::clicked, this, [this]() { setRightTab(true); });
    connect(m_logTabBtn, &QPushButton::clicked, this, [this]() { setRightTab(false); });
    connect(zoomOutBtn, &QPushButton::clicked, m_controller, &l2h::AppController::zoomOut);
    connect(zoomInBtn, &QPushButton::clicked, m_controller, &l2h::AppController::zoomIn);
    connect(reloadBtn, &QPushButton::clicked, m_controller, &l2h::AppController::refreshPreview);
    connect(browserBtn, &QPushButton::clicked, m_controller, &l2h::AppController::openInBrowser);

    return panel;
}

void MainWindow::buildUi()
{
    QWidget *central = new QWidget;
    central->setObjectName(QStringLiteral("centralRoot"));
    QVBoxLayout *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    QWidget *topBar = new QWidget;
    topBar->setObjectName(QStringLiteral("topBar"));
    topBar->setFixedHeight(52);
    QHBoxLayout *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(16, 8, 16, 8);
    QLabel *appLabel = new QLabel(l2h::ui::AppTitle);
    appLabel->setStyleSheet(QStringLiteral("font-size: 18px; font-weight: 700; color: #1f2328;"));
    QPushButton *openTopBtn = new QPushButton(l2h::ui::OpenTex);
    openTopBtn->setObjectName(QStringLiteral("btnOpenTop"));
    QPushButton *saveTopBtn = new QPushButton(l2h::ui::SaveSource);
    QPushButton *helpBtn = new QPushButton(l2h::ui::UserGuide);
    QPushButton *aboutBtn = new QPushButton(l2h::ui::AboutLicense);
    topLayout->addWidget(appLabel);
    topLayout->addStretch();
    topLayout->addWidget(openTopBtn);
    topLayout->addWidget(saveTopBtn);
    topLayout->addWidget(helpBtn);
    topLayout->addWidget(aboutBtn);
    rootLayout->addWidget(topBar);

    QWidget *guideRow = new QWidget;
    QHBoxLayout *guideLayout = new QHBoxLayout(guideRow);
    guideLayout->setContentsMargins(16, 8, 16, 8);
    guideLayout->setSpacing(12);
    guideLayout->addWidget(buildGuideCard(l2h::ui::GuideTitle1, l2h::ui::GuideBody1), 1);
    guideLayout->addWidget(buildGuideCard(l2h::ui::GuideTitle2, l2h::ui::GuideBody2), 1);
    guideLayout->addWidget(buildGuideCard(l2h::ui::GuideTitle3, l2h::ui::GuideBody3), 1);
    rootLayout->addWidget(guideRow);

    QWidget *splitterWrap = new QWidget;
    QHBoxLayout *wrapLayout = new QHBoxLayout(splitterWrap);
    wrapLayout->setContentsMargins(16, 0, 16, 8);
    m_splitter = new QSplitter(Qt::Horizontal);
    m_splitter->setObjectName(QStringLiteral("mainSplitter"));
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setHandleWidth(6);
    m_splitter->addWidget(buildLeftPanel());
    m_splitter->addWidget(buildCenterPanel());
    m_splitter->addWidget(buildRightPanel());
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setStretchFactor(2, 2);
    m_splitter->setSizes({300, 490, 590});
    wrapLayout->addWidget(m_splitter);
    rootLayout->addWidget(splitterWrap, 1);

    QWidget *statusBar = new QWidget;
    statusBar->setObjectName(QStringLiteral("statusBar"));
    statusBar->setFixedHeight(30);
    QHBoxLayout *statusLayout = new QHBoxLayout(statusBar);
    statusLayout->setContentsMargins(16, 3, 16, 4);
    m_statusLabel = new QLabel(m_controller->statusText());
    m_statusLabel->setStyleSheet(QStringLiteral("color: #1f2328; font-size: 12px;"));
    QLabel *shortcutLabel = new QLabel(l2h::ui::ShortcutHint);
    shortcutLabel->setStyleSheet(QStringLiteral("color: #57606a; font-size: 12px;"));
    statusLayout->addWidget(m_statusLabel);
    statusLayout->addStretch();
    statusLayout->addWidget(shortcutLabel);
    rootLayout->addWidget(statusBar);
    setCentralWidget(central);

    connect(openTopBtn, &QPushButton::clicked, this, &MainWindow::onOpenClicked);
    connect(saveTopBtn, &QPushButton::clicked, this, [this]() { runSave(false); });
    connect(helpBtn, &QPushButton::clicked, this, &MainWindow::showHelpDialog);
    connect(aboutBtn, &QPushButton::clicked, this, &MainWindow::showAboutDialog);

    auto addShortcut = [this](const QKeySequence &seq, std::function<void()> fn) {
        QShortcut *sc = new QShortcut(seq, this);
        sc->setContext(Qt::WindowShortcut);
        connect(sc, &QShortcut::activated, this, std::move(fn));
    };
    addShortcut(QKeySequence(QStringLiteral("Ctrl+O")), [this]() { onOpenClicked(); });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+S")), [this]() { runSave(false); });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+S")), [this]() { onSaveAsClicked(); });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+Return")), [this]() { m_controller->convertNow(); });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+E")), [this]() { onExportClicked(); });
    addShortcut(QKeySequence(QStringLiteral("Ctrl+F")), [this]() { m_findBarToggle->setChecked(true); });
}

void MainWindow::applyStyle()
{
    setStyleSheet(QStringLiteral(R"QSS(
QWidget#centralRoot, QWidget#panel { background: #ffffff; }
QWidget#topBar { background: #ffffff; border-bottom: 1px solid #e5e7eb; }
QWidget#statusBar { background: #f6f8fa; border-top: 1px solid #e5e7eb; }
QWidget#centralRoot { background-color: #f5f6f8; }
QFrame#guideCard { background: #ffffff; border: 1px solid #e5e7eb; border-radius: 8px; }
QWidget#panel { border: 1px solid #dfe3e8; border-radius: 8px; }
QGroupBox { font-weight: 600; color: #1f2328; border: 1px solid #e5e7eb; border-radius: 6px; margin-top: 10px; padding-top: 10px; }
QGroupBox::title { subcontrol-origin: margin; left: 8px; padding: 0 4px; }
QPushButton { background: #ffffff; border: 1px solid #d0d7de; border-radius: 6px; padding: 5px 10px; color: #1f2328; font-size: 13px; }
QPushButton:hover { background: #f3f4f6; }
QPushButton:disabled { color: #8c959f; background: #f6f8fa; }
QPushButton[primary="true"] { background: #2563eb; border-color: #2563eb; color: #ffffff; font-weight: 600; }
QPushButton[primary="true"]:hover { background: #1d4ed8; }
QPushButton[primary="true"]:disabled { background: #93c5fd; border-color: #93c5fd; }
QPushButton:checked { background: #e8f0fe; border-color: #93c5fd; color: #1d4ed8; }
QComboBox, QLineEdit { background: #ffffff; border: 1px solid #d0d7de; border-radius: 5px; padding: 4px 7px; color: #1f2328; selection-background-color: #b6d7ff; }
QComboBox:focus, QLineEdit:focus { border-color: #2563eb; }
QSplitter::handle { background: #f5f6f8; }
QScrollBar:vertical { width: 10px; background: transparent; }
QScrollBar::handle:vertical { background: #d0d7de; border-radius: 5px; min-height: 24px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }
)QSS"));
}

void MainWindow::connectController()
{
    connect(m_editor, &QPlainTextEdit::textChanged, this, [this]() {
        m_controller->setSourceText(m_editor->toPlainText());
    });
    connect(m_controller, &l2h::AppController::sourceTextChanged, this, [this]() {
        if (m_editor->toPlainText() != m_controller->sourceText()) {
            QSignalBlocker blocker(m_editor);
            m_editor->setPlainText(m_controller->sourceText());
            m_editor->moveCursor(QTextCursor::Start);
        }
        const int line = m_editor->textCursor().blockNumber() + 1;
        m_cursorPosLabel->setText(QStringLiteral("第 %1 行，共 %2 行")
                                      .arg(line).arg(m_editor->blockCount()));
    });
    connect(m_controller, &l2h::AppController::externalTextLoaded, this, [this](const QString &text) {
        QSignalBlocker blocker(m_editor);
        m_editor->setPlainText(text);
        m_editor->moveCursor(QTextCursor::Start);
        m_cursorPosLabel->setText(QStringLiteral("第 1 行，共 %1 行").arg(m_editor->blockCount()));
    });
    connect(m_editor, &QPlainTextEdit::cursorPositionChanged, this, [this]() {
        const int line = m_editor->textCursor().blockNumber() + 1;
        m_cursorPosLabel->setText(QStringLiteral("第 %1 行，共 %2 行").arg(line).arg(m_editor->blockCount()));
        m_controller->setCursorLine(line);
    });

    auto refreshDocLabels = [this]() { m_docTitleLabel->setText(m_controller->documentTitle()); };
    connect(m_controller, &l2h::AppController::dirtyChanged, this, refreshDocLabels);
    connect(m_controller, &l2h::AppController::filePathChanged, this, refreshDocLabels);

    connect(m_controller, &l2h::AppController::engineIndexChanged, this, [this]() {
        const QSignalBlocker b(m_engineCombo);
        m_engineCombo->setCurrentIndex(m_controller->engineIndex());
        m_customCmdWidget->setVisible(m_controller->engineIndex() == l2h::CustomEngine);
    });
    connect(m_controller, &l2h::AppController::mathIndexChanged, this, [this]() {
        const QSignalBlocker b(m_mathCombo);
        m_mathCombo->setCurrentIndex(m_controller->mathIndex());
    });
    connect(m_controller, &l2h::AppController::styleIndexChanged, this, [this]() {
        const QSignalBlocker b(m_styleCombo);
        m_styleCombo->setCurrentIndex(m_controller->styleIndex());
    });
    connect(m_controller, &l2h::AppController::autoPreviewChanged, this, [this]() {
        const QSignalBlocker b(m_autoCheck);
        m_autoCheck->setChecked(m_controller->autoPreview());
    });
    connect(m_controller, &l2h::AppController::singleFileExportChanged, this, [this]() {
        const QSignalBlocker b(m_singleFileCheck);
        m_singleFileCheck->setChecked(m_controller->singleFileExport());
    });
    connect(m_controller, &l2h::AppController::customCommandChanged, this, [this]() {
        if (!m_customCmdEdit->hasFocus()) {
            const QSignalBlocker b(m_customCmdEdit);
            m_customCmdEdit->setText(m_controller->customCommand());
        }
    });
    connect(m_controller, &l2h::AppController::customCssPathChanged, this, [this]() {
        m_cssPathEdit->setText(m_controller->customCssPath());
        m_cssPathEdit->setToolTip(m_controller->customCssPath());
    });

    auto updateBackendLabel = [this]() {
        m_backendStatusLabel->setText(m_controller->backendStatus());
        const QString color = m_controller->backendAvailable()
            ? QStringLiteral("#1a7f37") : QStringLiteral("#cf222e");
        m_backendStatusLabel->setStyleSheet(
            QStringLiteral("color: %1; font-size: 12px;").arg(color));
        m_customCmdWidget->setVisible(m_controller->engineIndex() == l2h::CustomEngine);
    };
    connect(m_controller, &l2h::AppController::backendStatusChanged, this, updateBackendLabel);
    connect(m_controller, &l2h::AppController::customCommandChanged, this, updateBackendLabel);
    updateBackendLabel();

    connect(m_controller, &l2h::AppController::busyChanged, this, [this]() {
        m_convertBtn->setEnabled(!m_controller->busy());
        m_exportBtn->setEnabled(!m_controller->busy());
        m_stopBtn->setEnabled(m_controller->busy());
        m_convertBtn->setText(m_controller->busy() ? QStringLiteral("正在转换…")
                                                   : l2h::ui::ConvertPreview);
    });
    connect(m_controller, &l2h::AppController::statusTextChanged, this, [this]() {
        m_statusLabel->setText(m_controller->statusText());
        m_statusLabel->setStyleSheet(QStringLiteral("color: %1; font-size: 12px;")
                                         .arg(m_controller->statusOk() ? QStringLiteral("#1f2328")
                                                                       : QStringLiteral("#cf222e")));
    });
    connect(m_controller, &l2h::AppController::logTextChanged, this, [this]() {
        m_logView->setPlainText(m_controller->logText());
        m_logView->moveCursor(QTextCursor::End);
    });
    connect(m_controller, &l2h::AppController::previewUrlChanged, this, [this]() {
        if (m_controller->previewUrl().isValid() && !m_controller->previewUrl().isEmpty()) {
            m_webView->load(m_controller->previewUrl());
            setRightTab(true);
        }
    });
    connect(m_controller, &l2h::AppController::reloadPreviewRequested, this, [this]() {
        m_webView->reload();
    });
    connect(m_controller, &l2h::AppController::conversionFinished, this,
            [this](bool ok, const QString &) {
                if (ok) {
                    setRightTab(true);
                } else if (m_controller->statusText().contains(QStringLiteral("失败"))) {
                    setRightTab(false);
                }
            });
    connect(m_controller, &l2h::AppController::exportCompleted, this,
            [this](bool ok, const QString &message) {
                if (!ok && !m_selfTest) {
                    showErrorMessage(QStringLiteral("导出失败"), message);
                }
            });
    connect(m_controller, &l2h::AppController::zoomFactorChanged, this, [this]() {
        m_webView->setZoomFactor(m_controller->zoomFactor());
        m_zoomLabel->setText(QStringLiteral("%1%").arg(qRound(m_controller->zoomFactor() * 100)));
    });
}

void MainWindow::setRightTab(bool preview)
{
    const QSignalBlocker b1(m_previewTabBtn);
    const QSignalBlocker b2(m_logTabBtn);
    m_previewTabBtn->setChecked(preview);
    m_logTabBtn->setChecked(!preview);
    m_rightStack->setCurrentIndex(preview ? 0 : 1);
}

bool MainWindow::confirmDiscardChanges()
{
    if (!m_controller->dirty() || m_selfTest) {
        return true;
    }
    QMessageBox box(this);
    box.setWindowTitle(QStringLiteral("保存修改"));
    box.setText(QStringLiteral("当前源码有未保存的修改。"));
    box.setInformativeText(QStringLiteral("要先把修改保存到文件吗？"));
    QPushButton *saveBtn = box.addButton(QStringLiteral("保存"), QMessageBox::AcceptRole);
    box.addButton(QStringLiteral("不保存"), QMessageBox::DestructiveRole);
    QPushButton *cancelBtn = box.addButton(QStringLiteral("取消"), QMessageBox::RejectRole);
    box.exec();
    if (box.clickedButton() == cancelBtn) {
        return false;
    }
    if (box.clickedButton() == saveBtn) {
        return runSave(m_controller->filePath().isEmpty()).isEmpty();
    }
    return true;
}

QString MainWindow::runSave(bool forceDialog)
{
    QUrl target;
    if (forceDialog || m_controller->filePath().isEmpty()) {
        const QString initial = m_controller->filePath().isEmpty()
            ? QDir::home().filePath(QStringLiteral("untitled.tex"))
            : m_controller->filePath();
        const QString path = QFileDialog::getSaveFileName(
            this, QStringLiteral("保存 LaTeX 源码"), initial,
            QStringLiteral("LaTeX 文件 (*.tex);;所有文件 (*)"));
        if (path.isEmpty()) {
            return QStringLiteral("已取消");
        }
        target = QUrl::fromLocalFile(path);
        const QString err = m_controller->saveFileAs(target);
        if (!err.isEmpty()) {
            showErrorMessage(QStringLiteral("无法保存文件"), err);
        }
        return err;
    }
    const QString err = m_controller->saveFile();
    if (!err.isEmpty()) {
        showErrorMessage(QStringLiteral("无法保存文件"), err);
    }
    return err;
}

void MainWindow::onSaveAsClicked()
{
    runSave(true);
}

void MainWindow::onOpenClicked()
{
    if (!confirmDiscardChanges()) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("打开 LaTeX 文件"), QDir::homePath(),
        QStringLiteral("LaTeX 文件 (*.tex);;所有文件 (*)"));
    if (path.isEmpty()) {
        return;
    }
    const QString err = m_controller->openFilePath(path);
    if (!err.isEmpty()) {
        showErrorMessage(QStringLiteral("无法打开文件"), err);
    }
}

void MainWindow::onExportClicked()
{
    const QString suggested = m_controller->filePath().isEmpty()
        ? QDir::home().filePath(QStringLiteral("latex-preview.html"))
        : QFileInfo(m_controller->filePath()).dir().filePath(
              QFileInfo(m_controller->filePath()).completeBaseName() + QStringLiteral(".html"));
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出 HTML"), suggested,
        QStringLiteral("HTML 文件 (*.html);;所有文件 (*)"));
    if (path.isEmpty()) {
        return;
    }
    m_controller->requestExport(QUrl::fromLocalFile(path));
}

void MainWindow::showErrorMessage(const QString &title, const QString &message)
{
    if (m_selfTest) {
        qWarning().noquote() << title << message;
        return;
    }
    QMessageBox box(QMessageBox::Warning, title, message, QMessageBox::Close, this);
    box.button(QMessageBox::Close)->setText(QStringLiteral("关闭"));
    box.exec();
}

void MainWindow::showHelpDialog()
{
    QDialog dialog(this);
    dialog.setWindowTitle(l2h::ui::UserGuide);
    dialog.resize(680, 600);
    QVBoxLayout *layout = new QVBoxLayout(&dialog);
    QTextBrowser *text = new QTextBrowser;
    text->setPlainText(l2h::ui::helpText());
    layout->addWidget(text);
    QPushButton *closeBtn = new QPushButton(QStringLiteral("知道了"));
    closeBtn->setProperty("primary", true);
    connect(closeBtn, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(closeBtn, 0, Qt::AlignRight);
    dialog.setStyleSheet(styleSheet());
    dialog.exec();
}

void MainWindow::showAboutDialog()
{
    QDialog dialog(this);
    dialog.setWindowTitle(l2h::ui::AboutLicense);
    dialog.resize(760, 600);
    QVBoxLayout *layout = new QVBoxLayout(&dialog);

    QComboBox *docSelect = new QComboBox;
    docSelect->addItem(QStringLiteral("许可与第三方摘要"), QString());
    docSelect->addItem(QStringLiteral("第三方组件清单（THIRD_PARTY_NOTICES.md）"), QStringLiteral("notices"));
    docSelect->addItem(QStringLiteral("GPL-3.0 许可证全文"), QStringLiteral("gpl3"));
    docSelect->addItem(QStringLiteral("LGPL-3.0 许可证全文"), QStringLiteral("lgpl3"));
    docSelect->addItem(QStringLiteral("GPL-2.0 许可证全文"), QStringLiteral("gpl2"));
    docSelect->addItem(QStringLiteral("Apache-2.0 许可证全文"), QStringLiteral("apache2"));
    layout->addWidget(docSelect);

    QTextBrowser *text = new QTextBrowser;
    text->setPlainText(l2h::ui::licenseSummaryText());
    layout->addWidget(text);

    connect(docSelect, &QComboBox::currentIndexChanged, this, [this, docSelect, text](int index) {
        const QString key = docSelect->itemData(index).toString();
        text->setPlainText(key.isEmpty() ? l2h::ui::licenseSummaryText()
                                         : m_controller->bundledLicenseText(key));
        text->verticalScrollBar()->setValue(0);
    });

    QPushButton *closeBtn = new QPushButton(QStringLiteral("知道了"));
    closeBtn->setProperty("primary", true);
    connect(closeBtn, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(closeBtn, 0, Qt::AlignRight);
    dialog.setStyleSheet(styleSheet());
    dialog.exec();
}

void MainWindow::insertSnippet(int index)
{
    QTextCursor cursor = m_editor->textCursor();
    const QString selected = cursor.selectedText();
    QString snippet;
    switch (index) {
    case 0:
        snippet = QLatin1Char('$') + (selected.isEmpty() ? QStringLiteral("a + b") : selected) + QLatin1Char('$');
        break;
    case 1:
        snippet = QStringLiteral("\\[\n") + (selected.isEmpty() ? QStringLiteral("E = mc^2") : selected)
            + QStringLiteral("\n\\]");
        break;
    case 2:
        snippet = QStringLiteral("\\section{%1}\n正文内容。\n")
                      .arg(selected.isEmpty() ? QStringLiteral("新章节") : selected);
        break;
    case 3:
        snippet = QStringLiteral("\\begin{tabular}{ll}\n\\hline\n列一 & 列二 \\\\\n"
                                 "\\hline\n内容一 & 内容二 \\\\\n\\hline\n\\end{tabular}\n");
        break;
    case 4:
        snippet = QStringLiteral("\\begin{itemize}\n  \\item 第一项\n  \\item 第二项\n\\end{itemize}\n");
        break;
    case 5:
        snippet = QStringLiteral("\\begin{figure}[htbp]\n  \\centering\n  \\includegraphics[width=0.6\\linewidth]{图片文件名}\n"
                                 "  \\caption{图注}\n\\end{figure}\n");
        break;
    }
    cursor.insertText(snippet);
    m_editor->setTextCursor(cursor);
    m_editor->setFocus();
}

bool MainWindow::findNext()
{
    const QString needle = m_findEdit->text();
    if (needle.isEmpty()) {
        return false;
    }
    if (m_editor->find(needle)) {
        return true;
    }
    QTextCursor cursor = m_editor->textCursor();
    cursor.movePosition(QTextCursor::Start);
    m_editor->setTextCursor(cursor);
    const bool found = m_editor->find(needle);
    if (!found) {
        m_controller->setMessage(QStringLiteral("没有找到“%1”").arg(needle), false);
    }
    return found;
}

void MainWindow::replaceOne()
{
    QTextCursor cursor = m_editor->textCursor();
    if (cursor.hasSelection() && cursor.selectedText() == m_findEdit->text()) {
        cursor.insertText(m_replaceEdit->text());
        m_editor->setTextCursor(cursor);
    }
    findNext();
}

void MainWindow::replaceAllOccurrences()
{
    const QString needle = m_findEdit->text();
    if (needle.isEmpty()) {
        return;
    }
    QTextCursor groupCursor(m_editor->document());
    groupCursor.beginEditBlock();
    int count = 0;
    QTextCursor searchCursor(m_editor->document());
    searchCursor.movePosition(QTextCursor::Start);
    while (true) {
        QTextCursor found = m_editor->document()->find(needle, searchCursor);
        if (found.isNull()) {
            break;
        }
        found.insertText(m_replaceEdit->text());
        searchCursor.setPosition(found.position());
        ++count;
        if (count > 100000) {
            break;
        }
    }
    groupCursor.endEditBlock();
    m_controller->setMessage(QStringLiteral("已替换 %1 处").arg(count));
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (confirmDiscardChanges()) {
        event->accept();
    } else {
        event->ignore();
    }
}
