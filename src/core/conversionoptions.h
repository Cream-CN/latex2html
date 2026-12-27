// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QString>

namespace l2h {

enum EngineIndex {
    PandocEngine = 0,
    Tex4htEngine = 1,
    CustomEngine = 2,
};

enum MathIndex {
    LocalMathJax = 0,
    MathML = 1,
    CdnMathJax = 2,
    RawTexMath = 3,
};

enum StyleIndex {
    CleanStyle = 0,
    PaperStyle = 1,
    NarrowStyle = 2,
};

struct ConversionOptions {
    int engineIndex = PandocEngine;
    int mathIndex = LocalMathJax;
    int styleIndex = CleanStyle;
    bool autoPreview = true;
    bool singleFileExport = true;
    QString customCommand;
    QString customCssPath;
};

} // namespace l2h
