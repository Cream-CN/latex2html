// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#include "backendcatalog.h"

#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QStandardPaths>

namespace l2h {

static QString quoteForDisplay(const QString &arg)
{
    if (arg.contains(QLatin1Char(' ')) || arg.contains(QLatin1Char('\t'))) {
        return QLatin1Char('"') + arg + QLatin1Char('"');
    }
    return arg;
}

QString BackendCatalog::executableForEngine(int engineIndex)
{
    switch (engineIndex) {
    case PandocEngine:
        return QStandardPaths::findExecutable(QStringLiteral("pandoc"));
    case Tex4htEngine:
        return QStandardPaths::findExecutable(QStringLiteral("htlatex"));
    default:
        return QString();
    }
}

QStringList BackendCatalog::splitCommandLine(const QString &commandLine, QString *error)
{
    QStringList result;
    QString current;
    bool inSingleQuote = false;
    bool inDoubleQuote = false;
    bool tokenStarted = false;

    for (int i = 0; i < commandLine.size(); ++i) {
        const QChar ch = commandLine.at(i);
        if (inSingleQuote) {
            if (ch == QLatin1Char('\'')) {
                inSingleQuote = false;
            } else {
                current.append(ch);
            }
            continue;
        }
        if (inDoubleQuote) {
            if (ch == QLatin1Char('"')) {
                inDoubleQuote = false;
            } else if (ch == QLatin1Char('\\') && i + 1 < commandLine.size()
                       && (commandLine.at(i + 1) == QLatin1Char('"')
                           || commandLine.at(i + 1) == QLatin1Char('\\'))) {
                current.append(commandLine.at(++i));
            } else {
                current.append(ch);
            }
            continue;
        }

        if (ch == QLatin1Char('\'')) {
            inSingleQuote = true;
            tokenStarted = true;
        } else if (ch == QLatin1Char('"')) {
            inDoubleQuote = true;
            tokenStarted = true;
        } else if (ch.isSpace()) {
            if (tokenStarted || !current.isEmpty()) {
                result.append(current);
                current.clear();
                tokenStarted = false;
            }
        } else if (ch == QLatin1Char('\\') && i + 1 < commandLine.size()
                   && commandLine.at(i + 1) != QLatin1Char(' ')) {
            current.append(ch);
        } else {
            current.append(ch);
            tokenStarted = true;
        }
    }

    if (inSingleQuote || inDoubleQuote) {
        if (error) {
            *error = QStringLiteral("命令里有未闭合的引号");
        }
        return {};
    }
    if (tokenStarted || !current.isEmpty()) {
        result.append(current);
    }
    return result;
}

QString BackendCatalog::backendStatusText(int engineIndex, const QString &customCommand)
{
    if (engineIndex == CustomEngine) {
        QString error;
        const QStringList parts = splitCommandLine(customCommand, &error);
        if (parts.isEmpty()) {
            return error.isEmpty() ? QStringLiteral("请填写自定义转换命令") : error;
        }
        QString program = parts.first();
        program.replace(QStringLiteral("{workdir}"), QDir::currentPath());
        QString resolved = program;
        if (QFileInfo(program).isAbsolute()) {
            if (!QFileInfo::exists(program)) {
                return QStringLiteral("找不到程序：%1").arg(program);
            }
        } else {
            resolved = QStandardPaths::findExecutable(program);
            if (resolved.isEmpty()) {
                return QStringLiteral("找不到程序：%1").arg(program);
            }
        }
        return QStringLiteral("已找到：%1").arg(QDir::toNativeSeparators(resolved));
    }

    const QString exe = executableForEngine(engineIndex);
    if (!exe.isEmpty()) {
        return QStringLiteral("已找到：%1").arg(QDir::toNativeSeparators(exe));
    }
    return engineIndex == Tex4htEngine
        ? QStringLiteral("未找到 htlatex，请先安装 TeX4ht")
        : QStringLiteral("未找到 pandoc，请先安装后再转换");
}

bool BackendCatalog::backendAvailable(int engineIndex, const QString &customCommand)
{
    if (engineIndex == CustomEngine) {
        QString error;
        const QStringList parts = splitCommandLine(customCommand, &error);
        if (parts.isEmpty()) {
            return false;
        }
        const QString program = parts.first();
        if (QFileInfo(program).isAbsolute()) {
            return QFileInfo::exists(program);
        }
        return !QStandardPaths::findExecutable(program).isEmpty();
    }
    return !executableForEngine(engineIndex).isEmpty();
}

CommandSpec BackendCatalog::buildCommand(const ConversionOptions &options,
                                         const QString &inputFile,
                                         const QString &outputFile,
                                         const QString &workDir,
                                         const QString &sourceDir,
                                         QString *error)
{
    CommandSpec spec;
    if (options.engineIndex == PandocEngine) {
        const QString pandoc = executableForEngine(PandocEngine);
        spec.program = pandoc.isEmpty() ? QStringLiteral("pandoc") : pandoc;
        spec.expectedHtmlFile = outputFile;
        spec.arguments = {
            inputFile,
            QStringLiteral("-f"),
            QStringLiteral("latex"),
            QStringLiteral("-t"),
            QStringLiteral("html5"),
            QStringLiteral("-s"),
        };
        if (!sourceDir.isEmpty()) {
            spec.arguments.append(QStringLiteral("--resource-path=")
                                  + sourceDir + QDir::listSeparator() + workDir);
        }
        switch (options.mathIndex) {
        case LocalMathJax:
            spec.arguments.append(QStringLiteral("--mathjax=mathjax/tex-svg.js"));
            break;
        case MathML:
            spec.arguments.append(QStringLiteral("--mathml"));
            break;
        case CdnMathJax:
            spec.arguments.append(
                QStringLiteral("--mathjax=https://cdn.jsdelivr.net/npm/mathjax@3.2.2/es5/tex-svg.js"));
            break;
        case RawTexMath:
            break;
        }
        spec.arguments << QStringLiteral("-o") << outputFile;
    } else if (options.engineIndex == Tex4htEngine) {
        const QString htlatex = executableForEngine(Tex4htEngine);
        spec.program = htlatex.isEmpty() ? QStringLiteral("htlatex") : htlatex;
        spec.arguments = {
            inputFile,
            QStringLiteral("xhtml,svg,charset=utf-8"),
            QStringLiteral("-cunihtf -utf8"),
        };
        const QString baseName = QFileInfo(inputFile).completeBaseName();
        spec.expectedHtmlFile = QDir(workDir).filePath(baseName + QStringLiteral(".html"));
    } else {
        const QStringList parts = splitCommandLine(options.customCommand, error);
        if (parts.isEmpty()) {
            if (error && error->isEmpty()) {
                *error = QStringLiteral("请填写自定义转换命令");
            }
            return spec;
        }
        bool hasInputPlaceholder = false;
        for (const QString &part : parts) {
            if (part.contains(QStringLiteral("{input}"))) {
                hasInputPlaceholder = true;
            }
        }
        if (!hasInputPlaceholder) {
            if (error) {
                *error = QStringLiteral("自定义命令里需要包含 {input} 占位符");
            }
            return spec;
        }
        auto expand = [&](QString token) {
            token.replace(QStringLiteral("{input}"), inputFile);
            token.replace(QStringLiteral("{output}"), outputFile);
            token.replace(QStringLiteral("{workdir}"), workDir);
            return token;
        };
        spec.program = expand(parts.first());
        for (int i = 1; i < parts.size(); ++i) {
            spec.arguments.append(expand(parts.at(i)));
        }
        spec.expectedHtmlFile = outputFile;
    }

    QStringList shownArgs;
    for (const QString &arg : spec.arguments) {
        shownArgs.append(quoteForDisplay(arg));
    }
    spec.displayCommand = quoteForDisplay(spec.program) + QLatin1Char(' ') + shownArgs.join(QLatin1Char(' '));
    return spec;
}

} // namespace l2h
