# latex2html

[![构建](https://github.com/Cream-CN/latex2html/actions/workflows/build.yml/badge.svg)](https://github.com/Cream-CN/latex2html/actions/workflows/build.yml)
[![nightly](https://img.shields.io/github/v/release/Cream-CN/latex2html?include_prereleases&sort=date&label=nightly)](https://github.com/Cream-CN/latex2html/releases)
[![网页版](https://github.com/Cream-CN/latex2html/actions/workflows/pages.yml/badge.svg)](https://github.com/Cream-CN/latex2html/actions/workflows/pages.yml)

把 LaTeX 源码转成 HTML，并在窗口里直接预览。提供 QtWidgets 和 QtQuick 两个版本，两边布局、按钮名称、快捷键和功能一致：

- **QtWidgets 版**：`latex2html-widgets`，使用 Qt Widgets + QWebEngineView。
- **QtQuick 版**：`latex2html-quick`，使用 QML（Qt Quick Controls）+ WebEngineView。
- 两个版本共用 `l2hcore`（转换进程、离线公式资源打包、单文件 HTML 导出、回环预览服务）和同一份界面文案。

## 网页版

不想装 Qt 和 pandoc 时，可以直接用网页版：<https://cream-cn.github.io/latex2html/>。页面在浏览器里完成转换，把 `.tex` 内容贴进中间栏即可看到预览，支持章节、列表、公式、图表、表格与代码块，导出的 HTML 可以直接给别人。

网页版和桌面版的差别写在页面的“使用说明”里，主要是这几点：

- 转换在浏览器内完成，不调用 pandoc，因此不支持宏包、`\input`、参考文献这类需要文件系统的写法。
- 公式由仓库内的 MathJax 3.2.2 渲染（SVG 输出，不需要字体文件），断网也能显示。
- 页面是纯静态文件，位于 `web/`，由 `.github/workflows/pages.yml` 发布到 GitHub Pages。

本地预览网页版：

```bash
bash scripts/prepare_web.sh          # 复制 MathJax 与许可文件到 web/
python3 -m http.server -d web 8000   # 打开 http://127.0.0.1:8000/
```

转换内核的单测用 node 跑：`node --test web/tests/converter.test.mjs`。界面自检用无头 chromium：`python3 scripts/check_web.py`，会检查行号、三栏、公式 SVG、表格、图片、缩放与导出，并把截图写到 `build-web/web-ui.png`。

## 我要什么

- 手上有一个 `.tex` 文件，或者一段现成的 LaTeX 代码，想直接看到网页效果。
- 希望中文、公式和表格在预览里能看清；断网时也能用本地 MathJax 查看公式。
- 能直接用系统里的 Pandoc 或 TeX4ht，也能填自己的转换命令。
- 转换完可以导出单个 HTML 文件，拷给别人双击就能打开。

## 这里怎么改

- 预览不对，直接在中间编辑器改源码；常用片段（行内公式、行间公式、章节、表格、无序列表、图片）从“插入”放进光标处。
- 公式显示方式在左栏“公式显示”里换：本地 MathJax（离线）、MathML、MathJax CDN、保留 LaTeX 原码。
- 页面字体、行宽、表格边框不顺眼，在左栏换“页面样式”，或选一个自己的 CSS 文件。
- 转换报错时看右边“转换日志”，里面有执行的完整命令、标准输出、错误输出和退出码。
- 想确认用了哪些第三方代码、各自受什么许可证约束，点右上角 **关于与许可**，在窗口里切换查看许可证原文和第三方清单。

## 这里怎么做

1. 点 **打开 .tex**（`Ctrl+O`）选文件，或点左栏 **载入示例** / 直接粘贴代码。
2. 在左栏确认转换工具、公式显示和页面样式。
3. 点 **转换并预览**（`Ctrl+Enter`）。默认开启“停止输入 1 秒后自动转换”，也可以取消勾选。
4. 在右边看 **HTML 预览**，需要时用 `缩小`、`放大`、`刷新预览` 或 **在浏览器打开** 检查外部浏览器效果。
5. 点 **导出 HTML…**（`Ctrl+E`）。默认勾选“导出为单个 HTML 文件”，会把本地脚本、样式和图片内嵌进一个 `.html` 文件。

## 常用快捷键

| 快捷键 | 作用 |
| --- | --- |
| `Ctrl+O` | 打开 `.tex` 文件 |
| `Ctrl+S` | 保存 LaTeX 源码 |
| `Ctrl+Shift+S` | 源码另存为 |
| `Ctrl+Enter` | 转换并预览 |
| `Ctrl+E` | 导出 HTML |
| `Ctrl+F` | 打开查找/替换栏 |

## 下载 Nightly 构建

主分支有提交（包括 PR 合并）时，Actions 会编译 Windows、Linux、macOS 三个平台，并为一个新的 Nightly 建立独立 Release。标签形如 `latex2html-nightly-20261227-6`（日期加重跑编号），每次都是新标签，不覆盖旧版本。也可以装完工具后自己编译，见下文。

包名由 Nightly 名称加平台段组成，例如 `latex2html-nightly-20261227-6-linux-x86_64-release.tar.gz`。平台段分别是 `linux-x86_64`、`windows-x64`、`macos-arm64`。每个平台提供三个包：

| 包 | 内容 |
| --- | --- |
| `*-release` | 优化编译，用于日常使用 |
| `*-debug` | 调试编译，不带优化，用于复现崩溃、定位问题 |
| `*-symbols` | 调试符号，Linux 为 `.debug`，Windows 为 `.pdb`，macOS 为 `dSYM` |

符号的用法：

- **Linux**：把 `.debug` 与可执行文件放在同一目录，`gdb` 会按 `.gnu_debuglink` 自动找到；也可以 `gdb -ex "symbol-file latex2html-widgets.debug"` 手动加载。
- **Windows**：在 WinDbg 或 Visual Studio 里把符号路径指向解压后的目录（里面是 `.pdb`）。
- **macOS**：把 `dSYM` 放在应用包旁边，`lldb` 会自动读取。

包内已包含 Qt 相关依赖（macOS 两个包都由 macdeployqt 处理，Windows 由 windeployqt 收集，Linux 使用系统 Qt）。macOS 的应用同时带 Qt 与 WebEngine，三个包加起来体积较大，下载时留意。两个版本都通过子进程调用转换工具，所以**三个平台都需要本机安装 pandoc**；公式由包内 MathJax 渲染，不联网。

## 持续集成

工作流在 `.github/workflows/build.yml`：推送到 `main`（含 PR 合并）或手动触发后，三个平台并行编译 Release 与 Debug，跑单元测试，再打包汇总成一次 Nightly Release。

- 单元测试用 `QT_QPA_PLATFORM=offscreen` 运行，不需要显示器；缺少 pandoc 时相关用例会 `QSKIP`，CI 里预装了 pandoc，所以端到端转换会真正执行。界面自检（`--self-test`）依赖 X11 或 Cocoa 窗口，没有放进 CI。
- 打包脚本放在 `packaging/`，本地同样能跑：

  ```bash
  bash packaging/package-linux.sh build-release build-debug dist latex2html-test
  ```

- macOS 产物是 `.app`，打包后做了临时签名（ad-hoc）。从下载目录直接打开时，系统可能仍要求在“系统设置 → 隐私与安全性”里放行。
- Windows 的调试版依赖 Visual C++ 调试运行库，一般只在装有 Visual Studio 的机器上能直接运行；发布版只需常规运行库。

## 运行依赖

程序本身通过子进程调用转换工具，不在内部链接 TeX 引擎：

- **Pandoc**（默认工具）：调用 `pandoc` 把 LaTeX 转成 HTML 片段，再用程序内置模板与样式包成完整 HTML。中文文档和公式推荐用 Pandoc。
- **TeX4ht**：调用系统 `htlatex`，固定附加 `xhtml,svg,charset=utf-8` 参数，用 `dvisvgm` 生成 SVG 公式（不依赖 `dvipng`）。TeX4ht 的默认 LaTeX 引擎对纯中文源码支持有限，中文主流程请选 Pandoc。
- **自定义命令**：自己写命令行，必须包含 `{input}` 占位符（可用 `{input}`、`{output}`、`{workdir}`）。程序直接拆分参数执行，不经过 shell。

Pandoc 自带的 `--mathjax` 模板会插入指向 `https://polyfill.io/...` 的外部脚本；这个域名曾发生供应链篡改事件，且在国内网络下容易超时阻塞公式渲染。程序在预览和导出时会剥掉指向 `polyfill.io` 的 `<script>` 标签，改用本地打包的 MathJax 3.2.2 `tex-svg.js` 渲染成 SVG 路径，因此公式输出不依赖外部字体文件。

## 编译环境与依赖安装（Ubuntu 22.04 / Qt 6.2+）

需要 CMake、C++17 编译器、Qt 6 开发包、Qt WebEngine 运行进程和 QML 模块。Ubuntu 22.04 下可安装：

```bash
sudo apt update
sudo apt install -y \
  build-essential cmake \
  qt6-base-dev qt6-declarative-dev qt6-webengine-dev qt6-webengine-dev-tools \
  libqt6webenginecore6-bin libqt6opengl6-dev libxkbcommon-dev \
  qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
  qml6-module-qtquick-window qml6-module-qtqml qml6-module-qtqml-models \
  qml6-module-qtwebchannel qml6-module-qtwebengine \
  xvfb fonts-noto-cjk pandoc
```

说明：

- `libqt6webenginecore6-bin` 提供 `/usr/lib/qt6/libexec/QtWebEngineProcess`，Ubuntu 的 `qt6-webengine-dev-tools` 不含这个可执行文件，漏装时预览区会是空白。
- `fonts-noto-cjk` 保证无头环境和中英文界面不缺中文字形。程序不随包分发字体文件。
- 若要使用 TeX4ht，再装系统 TeX Live 中提供 `htlatex` 与 `dvisvgm` 的包（如 `texlive-extra-utils`、`dvisvgm`）。

## 构建与运行

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel

./build/latex2html-widgets   # QtWidgets 版
./build/latex2html-quick     # QtQuick 版
```

CMake 配置时若提示 `Could NOT find WrapVulkanHeaders`，只是 Qt6Gui 附带模块的可选 Vulkan 头未安装，不影响这里的两个目标编译。

预览通过程序内置的本地回环 HTTP 服务（`127.0.0.1` 随机端口）加载 HTML，让本地 MathJax 脚本能在正常网页安全上下文里运行。服务只监听本机回环地址、只接受 `GET`/`HEAD`，并校验路径防止目录穿越。

单次转换默认超时 90 秒；正在转换时点“停止”可终止子进程。

## 测试与 Xvfb 无头自检

跑核心单元测试：

```bash
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

跑一键脚本完成构建、单测和两套 UI 的 Xvfb 自检（实际点击按钮、转换示例文档、检查 DOM 中公式 SVG 数量、切换日志页、操作许可弹窗、导出单文件 HTML 并保存截图）：

```bash
bash scripts/run_xvfb_tests.sh
```

默认使用 `build/` 目录；可用 `BUILD_DIR=/path/to/build JOBS=4 bash scripts/run_xvfb_tests.sh` 覆盖。

自检截图和日志写到 `build/screenshots/` 下（`widgets-ui.png`、`quick-ui.png` 及对应 `.log`）。脚本会检查进程退出码、`SELF_TEST_OK` 标记，以及 QML 日志里是否出现 `TypeError` / `ReferenceError` / `SELF_TEST_FAIL`。

也可以手动运行单套自检（无显示器环境）：

```bash
xvfb-run -a -s "-screen 0 1600x1000x24" env \
  QT_QPA_PLATFORM=xcb QT_QUICK_BACKEND=software LIBGL_ALWAYS_SOFTWARE=1 \
  QTWEBENGINE_CHROMIUM_FLAGS="--no-sandbox --disable-gpu" \
  ./build/latex2html-quick --self-test --screenshot build/screenshots/quick-ui.png
```

`--no-sandbox` 用于容器或无用户命名空间的隔离环境；日常桌面运行不需要加这个参数。

## 目录结构

- `src/core/`：转换控制器、后端参数构造、LaTeX 高亮器、HTML 打包器、本地回环预览服务。
- `src/widgets/`：QtWidgets 界面与自检。
- `src/quick/`、`src/quick/qml/`：QtQuick 桥接层、QML 界面与自检。
- `src/shared/app_labels.h`：两套界面共用的按钮名称、提示卡、帮助与许可摘要文案。
- `third_party/mathjax/`：未修改的 MathJax 3.2.2 `tex-svg.js` 及上游 LICENSE。
- `scripts/fetch_mathjax.py`：按固定 SHA-256 校验并重新拉取 MathJax 单文件。
- `scripts/run_xvfb_tests.sh`：单元测试与双版本 Xvfb 自检脚本。
- `docs/ui-spec.md`：两个版本共同遵守的布局、文案与快捷键约定。
- `THIRD_PARTY_NOTICES.md`、`LICENSES/`：第三方组件版权与许可证说明及许可证原文。

## 开源许可

本项目源码遵循仓库根目录的 **GNU General Public License v3.0**（GPL-3.0-only，见 [LICENSE](LICENSE)）。源码文件头部使用 SPDX 短标识 `SPDX-License-Identifier: GPL-3.0-only`。

- **Qt 6**：以动态链接方式使用系统共享库，Qt 开源模块按其各自的 LGPL-3.0、GPL-2.0 或 GPL-3.0 条款授权；Qt WebEngine 内含的 Chromium 等第三方代码适用 BSD、MIT、Apache-2.0 等许可证（详见发行版 Qt 包的 copyright 文件）。
- **MathJax 3.2.2**：Apache License 2.0，随附于 `third_party/mathjax/LICENSE`，`tex-svg.js` 文件未经修改，其 SHA-256 记录于 `THIRD_PARTY_NOTICES.md`。
- **Pandoc（GPL-2.0-or-later）** 与 **TeX4ht（LPPL-1.3 / LPPL-1.3c）**：作为外部进程运行，不链接进本程序。

完整第三方清单、再分发核对清单与许可证全文见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) 和 `LICENSES/` 目录，也可在程序内点击“关于与许可”查看。

CI 发布的每个二进制包内都附带 `LICENSE`、`THIRD_PARTY_NOTICES.md`、`LICENSES/` 和 `BUILD_INFO.txt`（写明标签、提交和源码地址），对应标签的完整源码可从本仓库获取。
