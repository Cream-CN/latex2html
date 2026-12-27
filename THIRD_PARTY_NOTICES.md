# 第三方组件与许可证说明

本文档列出本程序随附分发的第三方文件、动态链接的库和调用的外部转换程序，以及对应的开源许可证说明。
项目自身的完整许可条款见根目录 `LICENSE`（GNU General Public License v3.0）。

## 1. 本程序源码

- 许可证：`GPL-3.0-only`（仅 GNU GPL 第 3 版，不含“或更新版本”选项）。
- 版权：Copyright (C) 2026 latex2html contributors。仓库初始结构由 Cream-CN 创建，历次修改见 Git 提交记录；源码文件头部的 `SPDX-License-Identifier: GPL-3.0-only` 标识本项目的许可。
- 使用、复制、修改和再分发条件：以 GPL-3.0-only 为准。分发二进制副本或修改版时，请同时提供：
  - 完整的 GPLv3 许可证文本（`LICENSE`）以及醒目的版权声明；
  - 对应的机器可读完整源代码（包括构建脚本和修改记录）；
  - 对文件修改所作的说明（GPLv3 第 5 条要求声明修改）。
- 本程序按“现状”提供，不附带任何明示或默示担保（见 `LICENSE` 第 15–16 条）。

## 2. 随本仓库和程序资源分发的第三方文件

### MathJax 3.2.2

- 文件位置：`third_party/mathjax/tex-svg.js`（编译进可执行程序资源 `:/web/mathjax/tex-svg.js`，预览时复制到临时目录，单文件导出时内嵌到 HTML `<script>` 标签中；网页版由 `scripts/prepare_web.sh` 复制到 `web/vendor/mathjax/tex-svg.js`，随 GitHub Pages 站点一同分发）。
- 版权归属：MathJax Consortium 及其贡献者（https://www.mathjax.org/ ，源码仓库 https://github.com/mathjax/MathJax ）。
- 许可证：`Apache License 2.0`（SPDX：`Apache-2.0`）。
  - 许可证全文：本目录 `LICENSES/Apache-2.0.txt`，以及 `third_party/mathjax/LICENSE`。
- 文件状态与校验：`tex-svg.js` 取自上游 npm 包 `mathjax@3.2.2` 的 `es5/tex-svg.js`，未作修改。
  - 文件大小：`2108580` 字节。
  - SHA-256：`d4295dc33744836935c1399feece5159577b34c5c8ffb9f1c6324cd82e03a882`。
  - 上游 npm tarball SHA-512（Subresource Integrity 格式）：`sha512-Bt+SSVU8eBG27zChVewOicYs7Xsdt40qm4+UpHyX7k0/O9NliPc+x77k1/FEsPsjKPZGJvtRZM1vO+geW0OhGw==`。
  - 上游包内只有 `package/LICENSE`，没有单独的 `NOTICE` 文件。
- 更新方式：`python3 scripts/fetch_mathjax.py` 会按固定版本和校验值下载并核对文件。更新版本时请同步更新本节的版本号和校验值。
- 说明：本程序不捆绑 MathJax 的其他字体或输入模块。默认 SVG 输出把字形绘制为矢量路径，导出或预览时不依赖本地字体文件。

## 3. 动态链接的 Qt 6 库

本程序通过动态链接调用系统安装的 Qt 共享库，不把 Qt 静态库链接进程序：

- 核心与界面：Qt Core、Gui、Network、Widgets（Widgets 界面及 QtQuick 版本的文件对话框）、Qml、Quick、Quick Controls 2、Test（仅自检与测试目标）。
- 预览：Qt WebEngineCore、WebEngineWidgets（Widgets 版）、WebEngineQuick（Quick 版），运行时需要 Qt WebEngine 渲染进程（Ubuntu/Debian 包中的 `libqt6webenginecore6-bin`）以及 Qt 资源 `.pak`、locales 等运行文件。
- 版权：The Qt Company Ltd. 及 Qt 项目贡献者（https://www.qt.io/ ，https://www.qt-project.org/ ）。
- 许可证：Qt 6 开源模块按各模块自身许可证授权（Ubuntu 22.04 包内 `qt6-base-dev` 版权声明列出 `LGPL-3` 或 `GPL-2`，上游 Qt 模块还提供 `LGPL-3.0-only` / `GPL-2.0-only` / `GPL-3.0-only` 等选项，具体以所使用 Qt 发行版的版权声明为准）。本程序整体按 GPL-3.0-only 发布，与各 Qt 模块的 GPL/LGPL 选项兼容。
- LGPL 说明：动态链接时，用户可以在符合 LGPL 条款的前提下替换系统中的 Qt 共享库（例如升级 Qt 小版本或替换为自行编译的兼容 Qt 库）。重新打包或分发 Qt 二进制库时，请保留其版权声明与许可证文本，并遵守对应 LGPL/GPL 条款。相关许可证文本：
  - `LICENSES/LGPL-3.0-only.txt`
  - `LICENSES/GPL-2.0.txt`
  - 仓库根目录 `LICENSE`（即 GPLv3，同时也是 `LICENSES/GPL-3.0-only.txt` 指向的内容）
- Qt 包内附带的第三方代码与声明：Qt 和 Qt WebEngine 包自身包含第三方代码（如 Chromium/Blink、Skia 等）。在 Debian/Ubuntu 上，完整的逐文件版权与许可证声明位于 `/usr/share/doc/qt6-base-dev/copyright`、`/usr/share/doc/qt6-declarative-dev/copyright` 和 `/usr/share/doc/libqt6webenginecore6/copyright`（其他发行版查看对应 Qt 包的 copyright 文档，或在 Chromium 内核中访问 `chrome://credits`）。
  - Qt WebEngine 内 Chromium 相关组件涉及的常见许可证包括 BSD-2-Clause、BSD-3-Clause、MIT、Apache-2.0、LGPL-2.1、MPL-2.0、Zlib 等（以各文件具体声明为准）。若单独打包分发 Qt WebEngine 二进制包，请一并打包其发行版附带的版权与第三方声明文件。

## 4. 外部转换程序（子进程调用，不链接进本程序，也不随本仓库分发二进制）

### Pandoc

- 作用：作为独立命令行程序由本程序通过 `QProcess` 启动，把 LaTeX 转换为 HTML。两者之间是独立进程调用，不进行库链接。
- 版权：Copyright (C) 2006–2023 John MacFarlane 及贡献者；Pandoc 内含少量不同版权但 GPL 兼容的代码（详见 Pandoc 发行包的 `COPYING.md` 或 Debian/Ubuntu 的 `/usr/share/doc/pandoc/copyright`）。
- 许可证：`GPL-2.0-or-later`（GNU General Public License 第 2 版或更高版本），全文见 `LICENSES/GPL-2.0.txt`。
- 注意：默认选择 Pandoc 与“本地 MathJax”时，Pandoc 的 HTML 模板会插入指向 `https://polyfill.io/v3/polyfill.min.js` 的外部脚本。本程序在预览和导出时会主动删除指向 `polyfill.io` 的 `<script>` 标签，改用本地 MathJax 渲染公式，因此不会运行该第三方外部脚本。
- 分发提醒：如果随本程序的安装包一起打包分发 Pandoc 二进制，请按 GPL-2.0-or-later 条款附上许可证、版权声明，并提供对应版本的 Pandoc 源代码及构建脚本；让用户自行通过系统包管理器安装 Pandoc 则不需要随包附带其二进制。

### TeX4ht（htlatex）

- 作用：作为外部 LaTeX 编译入口由本程序启动（参数含 `xhtml,svg,charset=utf-8`），公式由系统 `dvisvgm` 生成 SVG。
- 版权与许可（核自 TeX Live 中 `tex4ht.sty` 与 `/usr/bin/htlatex` 文件头）：
  - Copyright 2009–2021 TeX Users Group
  - Copyright 1996–2009 Eitan M. Gurari
  - `tex4ht.sty`：按 LaTeX Project Public License `LPPL-1.3c` 或更新版本发布，维护状态为 `maintained`，当前维护者 TeX4ht Project（https://tug.org/tex4ht）。
  - `htlatex` 脚本：按 LPPL `1.3` 或更新版本发布（以各脚本文件头声明为准）。
  - LPPL 原文说明可通过 LaTeX Project 网站 `https://www.latex-project.org/lppl.txt` 或在安装了 TeX Live 的机器上执行 `texdoc lppl` 查看。
- TeX Live 的其他组件（如 LaTeX 内核、各宏包、TeX 引擎）由用户自行安装并遵循其各自许可证（多数为 LPPL，部分为 GPL 或其他开源许可证）。本程序只把生成的中间文件写入独立临时目录，编译产物由用户自行决定是否分发。

### 自定义命令

用户可在“转换工具”里选择“自定义命令”并填写任意命令行。该命令由用户指定并在其本机直接运行，不经过本程序的 shell 解释。自定义外部工具及其输出内容的许可证和使用条件由该工具的提供方及用户自行确定，与本程序的开源许可互不影响，但受各自许可证约束。

## 5. 字体与页面资源

- 本仓库和程序不附带任何字体文件。界面和源码编辑器优先使用系统已安装的 Noto Sans CJK SC（该字体本身按 SIL Open Font License 1.1 发布），未安装时由操作系统回退到其他字体。
- 导出的 HTML 中的样式表由本程序生成（`l2h-theme` 样式），字体名称只作为 CSS 字体族引用，不把字体二进制嵌入导出文件。
- 预览使用本机回环地址（`127.0.0.1` 随机端口）提供当前转换临时目录中的文件。该服务只接受 GET/HEAD，限制在已注册的临时目录内，阻止路径穿越；不会监听外部网卡地址，也不会提供目录之外的文件。

## 6. 发布前合规核对清单

1. 源码或源码压缩包中保留 `LICENSE`、`THIRD_PARTY_NOTICES.md`、`LICENSES/` 和 `third_party/mathjax/LICENSE`。
2. 发布二进制包时附带上述文件（本程序“关于与许可”窗口内已内置查看上述文本的入口），并标明本版本相对于上游的修改。
3. 如果打包了 Qt 共享库或 Qt WebEngine 运行资源，附上对应 Qt 包的版权声明与 LGPL/GPL 许可证文本，并说明替换 Qt 共享库的方法。
4. 如果打包了 Pandoc 或 TeX Live 的可执行程序，分别按 GPL-2.0-or-later、LPPL 的条款附上许可文本、声明与对应源码获取方式；仅声明为系统前置依赖则更简单。
5. 如果修改了 `third_party/mathjax/tex-svg.js`，按 Apache-2.0 第 4 条标注修改并保留许可证与版权声明；未修改时也请保留原有许可证文件。
