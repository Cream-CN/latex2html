// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "conversionoptions.h"

#include <QString>
#include <QStringList>

namespace l2h {

struct CommandSpec {
    QString program;
    QStringList arguments;
    QString expectedHtmlFile;
    QString displayCommand;
};

class BackendCatalog
{
public:
    static QString executableForEngine(int engineIndex);
    static QString backendStatusText(int engineIndex, const QString &customCommand);
    static bool backendAvailable(int engineIndex, const QString &customCommand);

    static QStringList splitCommandLine(const QString &commandLine, QString *error = nullptr);
    static CommandSpec buildCommand(const ConversionOptions &options,
                                    const QString &inputFile,
                                    const QString &outputFile,
                                    const QString &workDir,
                                    const QString &sourceDir,
                                    QString *error = nullptr);
};

} // namespace l2h
