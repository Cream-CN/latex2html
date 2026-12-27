// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "conversionoptions.h"

#include <QString>

namespace l2h {

class HtmlPackager
{
public:
    static QString prepareForPreview(const QString &html,
                                     const ConversionOptions &options,
                                     QString *warning = nullptr);

    static bool exportHtml(const QString &sourceHtmlPath,
                           const QString &targetHtmlPath,
                           bool singleFile,
                           QString *error = nullptr);

    static QString themeCss(int styleIndex);

private:
    static bool writeSingleFile(const QString &sourceHtmlPath,
                                QString *outHtml,
                                QString *error);
};

} // namespace l2h
