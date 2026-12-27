// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QString>
#include <QStringList>

namespace l2h::ui {

inline const QString AppTitle = QStringLiteral("LaTeX 转 HTML");
inline const QString OpenTex = QStringLiteral("打开 .tex");
inline const QString SaveSource = QStringLiteral("保存源码");
inline const QString UserGuide = QStringLiteral("使用说明");
inline const QString AboutLicense = QStringLiteral("关于与许可");

inline const QString GuideTitle1 = QStringLiteral("1. 我要什么");
inline const QString GuideBody1 = QStringLiteral("选 .tex 文件或粘贴代码，左边选公式和页面样式。");
inline const QString GuideTitle2 = QStringLiteral("2. 这里怎么改");
inline const QString GuideBody2 = QStringLiteral("在中间改源码，需要时插入公式、章节、表格或列表。");
inline const QString GuideTitle3 = QStringLiteral("3. 这里怎么做");
inline const QString GuideBody3 = QStringLiteral("点“转换并预览”，右边看效果，满意后导出 HTML。");

inline const QString PanelWhat = QStringLiteral("我要什么");
inline const QString PanelEdit = QStringLiteral("这里怎么改");
inline const QString PanelDo = QStringLiteral("这里怎么做");

inline const QString ConvertPreview = QStringLiteral("转换并预览");
inline const QString Stop = QStringLiteral("停止");
inline const QString ExportHtml = QStringLiteral("导出 HTML…");
inline const QString PreviewTab = QStringLiteral("HTML 预览");
inline const QString LogTab = QStringLiteral("转换日志");
inline const QString OpenBrowser = QStringLiteral("在浏览器打开");
inline const QString ReloadPreview = QStringLiteral("刷新预览");
inline const QString ShortcutHint = QStringLiteral("Ctrl+O 打开  Ctrl+S 保存  Ctrl+Enter 转换  Ctrl+E 导出");

inline const QStringList EngineNames = {
    QStringLiteral("Pandoc"),
    QStringLiteral("TeX4ht (htlatex)"),
    QStringLiteral("自定义命令"),
};

inline const QStringList MathNames = {
    QStringLiteral("本地 MathJax（离线）"),
    QStringLiteral("MathML（现代浏览器）"),
    QStringLiteral("MathJax CDN（联网）"),
    QStringLiteral("保留 LaTeX 原码"),
};

inline const QStringList StyleNames = {
    QStringLiteral("简洁阅读"),
    QStringLiteral("论文排版"),
    QStringLiteral("窄栏笔记"),
};

inline const QStringList SnippetNames = {
    QStringLiteral("行内公式"),
    QStringLiteral("行间公式"),
    QStringLiteral("章节"),
    QStringLiteral("表格"),
    QStringLiteral("无序列表"),
    QStringLiteral("图片"),
};

inline QString licenseSummaryText()
{
    return QStringLiteral(
        "LaTeX 转 HTML\n\n"
        "本项目源码遵循 GNU General Public License v3.0（GPL-3.0-only）发布。"
        "你可以自由使用、复制、修改和分发本程序；分发修改版或副本时，请保留版权声明、"
        "GPLv3 许可证文本，并公开对应的源代码。程序不提供任何担保。\n\n"
        "第三方组件：\n"
        "• Qt 6（Core、Gui、Network、Widgets、Qml、Quick、WebEngine 等）：Qt Company 及贡献者。"
        "本程序通过动态链接调用系统中的 Qt 共享库。Qt 开源模块按各模块的 LGPL-3.0、GPL-2.0 或 GPL-3.0 "
        "条款授权；Qt WebEngine 内含 Chromium、Blink、Skia 等第三方代码，受 BSD、MIT、Apache-2.0、"
        "LGPL-2.1 等许可证约束，完整声明见对应 Qt 包的 copyright 文件和 Chromium 组件声明。\n"
        "• MathJax 3.2.2（本地资源 mathjax/tex-svg.js）：MathJax Consortium 及贡献者，"
        "采用 Apache License 2.0；文件未经修改，LICENSE 原文随 third_party/mathjax/ 一并提供。\n\n"
        "外部转换程序（作为子进程运行，不链接进本程序）：\n"
        "• Pandoc：按 GPL-2.0-or-later 发布的外部命令行程序（John MacFarlane 等）。\n"
        "• TeX4ht / htlatex：外部工具，Copyright TeX Users Group 与 Eitan M. Gurari，"
        "tex4ht 宏包按 LPPL-1.3c 或更新版本、htlatex 脚本按 LPPL 1.3 或更新版本发布。\n"
        "• 自定义命令：由使用者自行指定，适用其各自许可证。\n\n"
        "本程序在预览和导出时会删除 Pandoc 模板默认插入的 polyfill.io 外部脚本，改由本地 MathJax 渲染公式。"
        "在下方切换可查看第三方清单与各许可证原文；源码包内对应 THIRD_PARTY_NOTICES.md 和 LICENSES/ 目录。");
}

inline QString helpText()
{
    return QStringLiteral(
        "1. 我要什么\n"
        "点“打开 .tex”读入文件，也可以直接在中间输入或粘贴 LaTeX。左边选择转换工具、"
        "公式显示方式和页面样式。默认的本地 MathJax 不用联网也能把公式画成清晰的矢量图。\n\n"
        "2. 这里怎么改\n"
        "中间是源码编辑器。顶部“插入”可放入行内公式、行间公式、章节、表格、列表和图片骨架；"
        "“查找替换”或 Ctrl+F 用来改重复出现的命令。自定义 CSS 会附加在页面样式后面。\n\n"
        "3. 这里怎么做\n"
        "点“转换并预览”或按 Ctrl+Enter。右边“HTML 预览”显示结果，“转换日志”显示完整命令和输出。"
        "转换出错时会自动切到日志页。确认效果后点“导出 HTML…”。\n\n"
        "转换工具说明\n"
        "• Pandoc：适合大多数章节、公式、表格和列表，中文文本直接可读。\n"
        "• TeX4ht (htlatex)：使用 TeX Live 编译器生成 SVG 公式，适合依赖复杂 LaTeX 宏包的文档；"
        "中文正文通常还需要专门的 TeX 配置。\n"
        "• 自定义命令：把命令拆成参数直接运行，不经过 shell 管道。命令里至少写上 {input}，"
        "还可以用 {output} 和 {workdir}。");
}

} // namespace l2h::ui
