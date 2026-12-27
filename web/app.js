// SPDX-License-Identifier: GPL-3.0-only
// 网页版的界面逻辑：编辑、转换、预览、导出。转换规则在 converter.js，这里只管交互。

(function () {
  'use strict';

  const $ = (id) => document.getElementById(id);
  const source = $('source');
  const highlightBox = $('highlight');
  const gutter = $('gutter');
  const preview = $('preview');
  const logBox = $('log');
  const statusEl = $('status');
  const fileLabel = $('file-name');
  const cursorInfo = $('cursor-info');
  const zoomLabel = $('zoom-label');
  const previewWrap = $('preview-wrap');

  const state = {
    fileName: '',
    dirty: false,
    zoom: 1,
    tab: 'preview',
    lastHtml: '',
    lastDoc: '',
    mathjaxSource: null,
  };

  const STORAGE_KEY = 'latex2html.web.state.v1';

  // ——— 样例文档 ———

  const EXAMPLE = [
    '\\documentclass{article}',
    '\\title{LaTeX 转 HTML 网页版}',
    '\\author{示例文档}',
    '\\date{2026 年}',
    '',
    '\\begin{document}',
    '\\maketitle',
    '',
    '\\section{这段文字从哪来}',
    '把 .tex 内容贴进中间栏，左边选公式与页面样式，点“转换并预览”就能看到 HTML。',
    '公式交给 MathJax 渲染，其余结构由浏览器内的转换器生成，不调用本机程序。',
    '',
    '\\section{公式}',
    '行内公式写成 $a^2 + b^2 = c^2$，行间公式单独成段：',
    '\\[',
    '  \\int_{0}^{1} x^2 \\,\\mathrm{d}x = \\frac{1}{3}',
    '\\]',
    '',
    '\\subsection{带编号的公式}',
    '\\begin{equation}',
    '  E = mc^2',
    '  \\label{eq:energy}',
    '\\end{equation}',
    '上式见\\eqref{eq:energy}。',
    '',
    '\\section{列表与强调}',
    '\\begin{itemize}',
    '  \\item \\textbf{粗体}与\\emph{强调}可以直接写。',
    '  \\item 列表可以嵌套：',
    '  \\begin{enumerate}',
    '    \\item 第一层是 itemize，',
    '    \\item 第二层换成 enumerate。',
    '  \\end{enumerate}',
    '\\end{itemize}',
    '',
    '\\section{表格}',
    '\\begin{table}',
    '  \\caption{三种页面样式的差别}',
    '  \\label{tab:styles}',
    '  \\begin{tabular}{lcr}',
    '    \\hline',
    '    样式 & 栏宽 & 适合 \\\\',
    '    \\hline',
    '    简洁阅读 & 760 & 一般文章 \\\\',
    '    论文排版 & 800 & 带公式的说明 \\\\',
    '    窄栏笔记 & 560 & 随手记 \\\\',
    '    \\hline',
    '  \\end{tabular}',
    '\\end{table}',
    '表格见\\ref{tab:styles}。',
    '',
    '\\section{图片与代码}',
    '\\begin{figure}',
    '  \\centering',
    '  \\includegraphics[width=0.5\\textwidth]{fig-demo.svg}',
    '  \\caption{随仓库提供的示例图}',
    '  \\label{fig:demo}',
    '\\end{figure}',
    '图片见\\ref{fig:demo}。代码块保留原样：',
    '',
    '\\begin{verbatim}',
    'pandoc -f latex -t html5 --mathjax -s doc.tex -o doc.html',
    '\\end{verbatim}',
    '',
    '\\section{这里做不到的事}',
    '浏览器读不到本机文件，\\texttt{\\textbackslash input} 与参考文献不会展开；',
    '需要这些能力时请用桌面版，它调用 pandoc 或 TeX4ht。',
    '',
    '\\end{document}',
  ].join('\n');

  // ——— 语法着色与行号 ———

  function highlight(text) {
    const esc = LaTeXDoc.escapeHtml;
    const out = [];
    let i = 0;
    while (i < text.length) {
      const ch = text[i];
      if (ch === '%') {
        let j = i;
        while (j < text.length && text[j] !== '\n') j++;
        out.push('<span class="tok-comment">' + esc(text.slice(i, j)) + '</span>');
        i = j;
        continue;
      }
      if (ch === '$') {
        const closer = text[i + 1] === '$' ? '$$' : '$';
        const end = text.indexOf(closer, i + closer.length);
        if (end >= 0) {
          out.push('<span class="tok-math">' + esc(text.slice(i, end + closer.length)) + '</span>');
          i = end + closer.length;
          continue;
        }
      }
      if (ch === '\\') {
        const m = text.slice(i).match(/^\\([A-Za-z]+\*?|.)/);
        if (m) {
          const isEnv = m[1] === 'begin' || m[1] === 'end';
          out.push('<span class="' + (isEnv ? 'tok-env' : 'tok-cmd') + '">' + esc('\\' + m[1]) + '</span>');
          i += 1 + m[1].length;
          continue;
        }
      }
      if (ch === '{' || ch === '}') {
        out.push('<span class="tok-group">' + ch + '</span>');
        i++;
        continue;
      }
      let j = i;
      while (j < text.length && !'\\$%{}'.includes(text[j])) j++;
      out.push(esc(text.slice(i, j)));
      i = j;
    }
    return out.join('');
  }

  function refreshEditor() {
    const text = source.value;
    highlightBox.innerHTML = highlight(text) + '\n';
    const lines = text.split('\n').length;
    let nums = '';
    for (let n = 1; n <= lines; n++) nums += n + '\n';
    gutter.textContent = nums;
    syncScroll();
    updateCursorInfo();
  }

  function syncScroll() {
    highlightBox.scrollTop = source.scrollTop;
    highlightBox.scrollLeft = source.scrollLeft;
    gutter.scrollTop = source.scrollTop;
  }

  function updateCursorInfo() {
    const upto = source.value.slice(0, source.selectionStart);
    const line = upto.split('\n').length;
    const total = source.value.split('\n').length;
    cursorInfo.textContent = '第 ' + line + ' 行，共 ' + total + ' 行';
  }

  // ——— 预览文档 ———

  const THEME_CSS = `
    :root { color-scheme: light; }
    body { margin: 0; padding: 28px 32px 48px; color: #1f2328; background: #fff;
      font-family: "PingFang SC", "Microsoft YaHei", "Noto Sans CJK SC", system-ui, sans-serif;
      font-size: 16px; line-height: 1.75; }
    h1, h2, h3, h4, h5 { line-height: 1.35; margin: 1.4em 0 .6em; }
    h1.doc-title { font-size: 1.9em; text-align: center; margin: .2em 0 .3em; }
    .doc-author, .doc-date { text-align: center; color: #57606a; margin: .1em 0; }
    p { margin: .75em 0; }
    a { color: #2563eb; }
    code { font-family: ui-monospace, Consolas, "Liberation Mono", monospace; font-size: .92em;
      background: #f3f4f6; padding: .1em .3em; border-radius: 3px; }
    pre.code { background: #f8f9fb; border: 1px solid #e5e7eb; border-radius: 4px;
      padding: 12px 14px; overflow-x: auto; }
    pre.code code { background: none; padding: 0; }
    .heading-number { color: #57606a; margin-right: .35em; }
    ul, ol { padding-left: 1.6em; margin: .6em 0; }
    li > p { margin: .25em 0; }
    dl.description dt { font-weight: 600; margin-top: .6em; }
    dl.description dd { margin: .2em 0 0 1.4em; }
    blockquote { margin: .8em 0; padding: .1em 1em; border-left: 3px solid #d0d7de; color: #444c56; }
    .center { text-align: center; }
    .flushright { text-align: right; }
    .verse { white-space: pre-wrap; }
    .abstract { background: #f8f9fb; border: 1px solid #e5e7eb; border-radius: 4px; padding: 4px 18px; margin: 1em 0; }
    .abstract h2 { font-size: 1em; }
    .smallcaps { font-variant: small-caps; }
    figure { margin: 1.2em 0; text-align: center; }
    figure img, img { max-width: 100%; height: auto; }
    figcaption { color: #57606a; font-size: .92em; margin-top: .5em; }
    .caption-label { font-weight: 600; color: #1f2328; margin-right: .5em; }
    table.tabular { border-collapse: collapse; margin: .8em auto; width: auto; }
    table.tabular th, table.tabular td { border: 1px solid #d0d7de; padding: 5px 12px; }
    table.tabular th { background: #f6f8fa; font-weight: 600; }
    table.tabular.align-l { text-align: left; }
    table.tabular.align-c th, table.tabular.align-c td { text-align: center; }
    table.tabular.align-r td { text-align: right; }
    table.float-table { margin: 1em auto; }
    table.float-table > tbody > tr > td { border: 0; padding: 0; }
    table.float-table caption { color: #57606a; font-size: .92em; margin-bottom: .5em; }
    .math-block { position: relative; margin: 1.1em 0; text-align: center; }
    .math-block .equation-number { position: absolute; right: 0; top: 50%; transform: translateY(-50%); color: #57606a; }
    mjx-container[display="true"] { margin: .4em 0 !important; }
    .footnotes { margin-top: 2em; border-top: 1px solid #e5e7eb; font-size: .9em; color: #444c56; }
    .footnote-ref a { text-decoration: none; }
    .unsupported { color: #b45309; background: #fff7ed; border-radius: 3px; padding: 0 2px; }
    .missing-ref { color: #b91c1c; }
    nav.toc { background: #f8f9fb; border: 1px solid #e5e7eb; border-radius: 4px; padding: 10px 16px; margin: 1em 0; }
    nav.toc ul { list-style: none; padding-left: 0; margin: 0; }
    nav.toc li { margin: .2em 0; }
    section.bibliography { margin-top: 1.4em; font-size: .95em; }
  `;

  const STYLE_CSS = {
    reading: `
      body { max-width: 760px; margin: 0 auto; }
      p { text-align: left; }
    `,
    paper: `
      body { max-width: 800px; margin: 0 auto; font-family: "Songti SC", "SimSun", Georgia, serif;
        font-size: 15px; line-height: 1.9; text-align: justify; }
      p { text-indent: 2em; }
      h1, h2, h3, h4 { font-family: "Heiti SC", "SimHei", "Segoe UI", sans-serif; }
      .doc-title { text-indent: 0; }
      figure figcaption, table.float-table caption { text-align: center; }
    `,
    narrow: `
      body { max-width: 560px; margin: 0 auto; font-size: 15px; line-height: 1.7; }
      pre.code { font-size: .85em; }
    `,
  };

  function mathJaxConfig() {
    return [
      '<script>',
      'window.MathJax = {',
      '  tex: { inlineMath: [["$", "$"], ["\\\\(", "\\\\)"]], displayMath: [["$$", "$$"], ["\\\\[", "\\\\]"]] },',
      '  svg: { fontCache: "local" },',
      '  options: { enableMenu: false },',
      '  startup: { typeset: true }',
      '};',
      '</script>',
    ].join('\n');
  }

  function buildDocument(bodyHtml, options) {
    const opts = options || {};
    const style = THEME_CSS + (STYLE_CSS[state.pageStyle()] || '');
    const math = opts.mathMode || 'mathjax';
    const parts = [
      '<!DOCTYPE html>',
      '<html lang="zh-CN"><head><meta charset="utf-8">',
      '<title>' + LaTeXDoc.escapeHtml(opts.title || 'LaTeX 转 HTML') + '</title>',
      '<style>' + style + '</style>',
    ];
    if (math === 'mathjax' && opts.includeMathJax !== false) {
      parts.push(mathJaxConfig());
      parts.push('<script src="' + (opts.mathjaxPath || 'vendor/mathjax/tex-svg.js') + '"></script>');
    }
    parts.push('</head><body>');
    parts.push(bodyHtml);
    parts.push('</body></html>');
    return parts.join('\n');
  }

  // ——— 转换 ———

  let convertTimer = null;

  function convertNow(reason) {
    const text = source.value;
    const start = performance.now();
    statusEl.textContent = '正在转换…';
    let result;
    try {
      result = LaTeXDoc.convert(text);
    } catch (err) {
      statusEl.textContent = '转换失败：' + (err && err.message ? err.message : String(err));
      logBox.textContent = '转换器抛出异常：\n' + (err && err.stack ? err.stack : String(err));
      showTab('log');
      return;
    }
    const cost = ((performance.now() - start) / 1000).toFixed(2);
    state.lastHtml = result.html;
    const doc = buildDocument(result.html, { title: metaTitle(result), mathMode: state.mathMode() });
    state.lastDoc = doc;
    if (state.tab === 'preview') {
      preview.srcdoc = doc;
    }

    const lines = [];
    lines.push('转换用时 ' + cost + ' 秒。');
    lines.push('块统计：段落 ' + result.stats.paragraphs + '，标题 ' + result.stats.headings +
      '，图 ' + result.stats.figures + '，表 ' + result.stats.tables + '，公式 ' + result.stats.equations + '。');
    if (result.warnings.length) {
      lines.push('');
      lines.push('需要处理的地方（共 ' + result.warnings.length + ' 处）：');
      result.warnings.forEach((w, idx) => lines.push((idx + 1) + '. ' + w));
    } else {
      lines.push('没有跳过的命令。');
    }
    logBox.textContent = lines.join('\n');
    statusEl.textContent = '转换完成，用时 ' + cost + ' 秒' + (result.warnings.length ? '，有 ' + result.warnings.length + ' 条提示' : '');
    saveState();
  }

  function metaTitle(result) {
    return result.meta && result.meta.title ? LaTeXDoc.plainText(result.meta.title) : 'LaTeX 转 HTML';
  }

  function scheduleConvert() {
    if (!state.autoConvert()) return;
    clearTimeout(convertTimer);
    convertTimer = setTimeout(() => convertNow('auto'), 1000);
  }

  // ——— 设置读取 ———

  state.mathMode = () => $('math-mode').value;
  state.pageStyle = () => $('page-style').value;
  state.autoConvert = () => $('auto-convert').checked;

  // ——— 视图切换与缩放 ———

  function showTab(name) {
    state.tab = name;
    document.querySelectorAll('.tab').forEach((btn) => {
      btn.classList.toggle('active', btn.dataset.tab === name);
    });
    const isPreview = name === 'preview';
    previewWrap.hidden = !isPreview;
    logBox.hidden = isPreview;
    if (isPreview && state.lastDoc) preview.srcdoc = state.lastDoc;
  }

  function applyZoom() {
    zoomLabel.textContent = Math.round(state.zoom * 100) + '%';
    preview.style.zoom = state.zoom;
  }

  // ——— 文件与导出 ———

  function setFileName(name) {
    state.fileName = name || '';
    fileLabel.textContent = (name || '未选择文件') + (state.dirty ? ' *' : '');
  }

  function markDirty() {
    state.dirty = true;
    setFileName(state.fileName);
  }

  function loadFile(file) {
    const reader = new FileReader();
    reader.onload = () => {
      source.value = String(reader.result || '');
      state.dirty = false;
      setFileName(file.name);
      refreshEditor();
      convertNow('open');
    };
    reader.onerror = () => {
      statusEl.textContent = '读取文件失败：' + (reader.error && reader.error.message ? reader.error.message : '未知原因');
    };
    reader.readAsText(file, 'utf-8');
  }

  function download(name, text, mime) {
    const blob = new Blob([text], { type: mime || 'text/plain;charset=utf-8' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = name;
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 4000);
  }

  async function exportHtml() {
    const result = LaTeXDoc.convert(source.value);
    const inline = $('inline-mathjax').checked;
    const parts = [];
    const style = THEME_CSS + (STYLE_CSS[state.pageStyle()] || '');
    parts.push('<!DOCTYPE html>');
    parts.push('<html lang="zh-CN"><head><meta charset="utf-8">');
    parts.push('<title>' + LaTeXDoc.escapeHtml(metaTitle(result)) + '</title>');
    parts.push('<style>' + style + '</style>');
    if (state.mathMode() === 'mathjax') {
      parts.push(mathJaxConfig());
      if (inline) {
        const text = await readMathJax();
        if (text) {
          parts.push('<script>' + text + '</script>');
        } else {
          parts.push('<script src="https://cdn.jsdelivr.net/npm/mathjax@3.2.2/es5/tex-svg.js"></script>');
          statusEl.textContent = '没有读到本地 MathJax，导出文件改为引用 CDN';
        }
      } else {
        parts.push('<script src="https://cdn.jsdelivr.net/npm/mathjax@3.2.2/es5/tex-svg.js"></script>');
      }
    }
    parts.push('</head><body>');
    parts.push(result.html);
    parts.push('</body></html>');

    const base = (state.fileName || 'document').replace(/\.(tex|ltx|txt)$/i, '');
    download(base + '.html', parts.join('\n'), 'text/html;charset=utf-8');
    statusEl.textContent = '已导出 ' + base + '.html';
  }

  async function readMathJax() {
    if (state.mathjaxSource) return state.mathjaxSource;
    try {
      const response = await fetch('vendor/mathjax/tex-svg.js');
      if (!response.ok) return null;
      state.mathjaxSource = await response.text();
      return state.mathjaxSource;
    } catch (err) {
      return null;
    }
  }

  function saveSource() {
    const base = (state.fileName || 'document').replace(/\.(tex|ltx|txt)$/i, '');
    download(base + '.tex', source.value, 'text/x-tex;charset=utf-8');
    state.dirty = false;
    setFileName(state.fileName);
    statusEl.textContent = '已保存 ' + base + '.tex';
  }

  // ——— 插入片段 ———

  const SNIPPETS = {
    'inline-math': '$x^2 + y^2 = r^2$',
    'display-math': '\\[\n  \\int_{0}^{1} f(x)\\,\\mathrm{d}x\n\\]',
    section: '\\section{新的小节}',
    table: '\\begin{table}\n  \\caption{说明}\n  \\begin{tabular}{lcr}\n    \\hline\n    名称 & 数量 & 备注 \\\\\n    \\hline\n    甲 & 1 & 待补 \\\\\n    \\hline\n  \\end{tabular}\n\\end{table}',
    list: '\\begin{itemize}\n  \\item 第一条\n  \\item 第二条\n\\end{itemize}',
    image: '\\begin{figure}\n  \\centering\n  \\includegraphics[width=0.6\\textwidth]{fig-demo.svg}\n  \\caption{说明}\n\\end{figure}',
  };

  function insertSnippet(text) {
    const start = source.selectionStart;
    const end = source.selectionEnd;
    source.value = source.value.slice(0, start) + text + source.value.slice(end);
    source.selectionStart = source.selectionEnd = start + text.length;
    markDirty();
    refreshEditor();
    source.focus();
    scheduleConvert();
  }

  // ——— 本地保存 ———

  function saveState() {
    try {
      localStorage.setItem(STORAGE_KEY, JSON.stringify({
        text: source.value,
        fileName: state.fileName,
        mathMode: state.mathMode(),
        pageStyle: state.pageStyle(),
        autoConvert: state.autoConvert(),
        inlineMathJax: $('inline-mathjax').checked,
        zoom: state.zoom,
      }));
    } catch (err) {
      // 隐私模式下 localStorage 可能不可写，忽略即可
    }
  }

  function restoreState() {
    let saved = null;
    try {
      saved = JSON.parse(localStorage.getItem(STORAGE_KEY) || 'null');
    } catch (err) {
      saved = null;
    }
    if (saved && typeof saved.text === 'string') {
      source.value = saved.text;
      state.fileName = saved.fileName || '';
      $('math-mode').value = saved.mathMode || 'mathjax';
      $('page-style').value = saved.pageStyle || 'reading';
      $('auto-convert').checked = saved.autoConvert !== false;
      $('inline-mathjax').checked = saved.inlineMathJax !== false;
      state.zoom = saved.zoom || 1;
    } else {
      source.value = EXAMPLE;
      state.fileName = '';
    }
  }

  // ——— 事件绑定 ———

  source.addEventListener('input', () => {
    markDirty();
    refreshEditor();
    scheduleConvert();
  });
  source.addEventListener('scroll', syncScroll);
  source.addEventListener('click', updateCursorInfo);
  source.addEventListener('keyup', updateCursorInfo);
  source.addEventListener('keydown', (event) => {
    if (event.key === 'Tab') {
      event.preventDefault();
      insertSnippet('  ');
    }
  });

  $('btn-open').addEventListener('click', () => $('file-input').click());
  $('btn-pick').addEventListener('click', () => $('file-input').click());
  $('file-input').addEventListener('change', (event) => {
    const file = event.target.files && event.target.files[0];
    if (file) loadFile(file);
    event.target.value = '';
  });

  $('btn-save').addEventListener('click', saveSource);
  $('btn-example').addEventListener('click', () => {
    source.value = EXAMPLE;
    state.dirty = false;
    setFileName('示例.tex');
    refreshEditor();
    convertNow('example');
  });

  $('btn-convert').addEventListener('click', () => convertNow('manual'));
  $('btn-export').addEventListener('click', exportHtml);

  $('btn-undo').addEventListener('click', () => { document.execCommand('undo'); refreshEditor(); });
  $('btn-redo').addEventListener('click', () => { document.execCommand('redo'); refreshEditor(); });

  $('insert-pick').addEventListener('change', (event) => {
    const key = event.target.value;
    if (key && SNIPPETS[key]) insertSnippet(SNIPPETS[key]);
    event.target.value = '';
    source.focus();
  });

  document.querySelectorAll('.tab').forEach((btn) => {
    btn.addEventListener('click', () => showTab(btn.dataset.tab));
  });

  $('btn-zoom-in').addEventListener('click', () => {
    state.zoom = Math.min(2, +(state.zoom + 0.1).toFixed(2));
    applyZoom();
    saveState();
  });
  $('btn-zoom-out').addEventListener('click', () => {
    state.zoom = Math.max(0.5, +(state.zoom - 0.1).toFixed(2));
    applyZoom();
    saveState();
  });
  $('btn-refresh').addEventListener('click', () => convertNow('refresh'));
  $('btn-browser').addEventListener('click', () => {
    if (!state.lastDoc) convertNow('browser');
    const blob = new Blob([state.lastDoc], { type: 'text/html;charset=utf-8' });
    window.open(URL.createObjectURL(blob), '_blank');
  });

  $('math-mode').addEventListener('change', () => { convertNow('setting'); });
  $('page-style').addEventListener('change', () => { convertNow('setting'); });
  $('inline-mathjax').addEventListener('change', saveState);
  $('auto-convert').addEventListener('change', saveState);

  $('btn-about').addEventListener('click', () => $('about-dialog').showModal());
  $('btn-help').addEventListener('click', () => $('help-dialog').showModal());

  document.addEventListener('keydown', (event) => {
    const ctrl = event.ctrlKey || event.metaKey;
    if (!ctrl) return;
    const key = event.key.toLowerCase();
    if (key === 'o') {
      event.preventDefault();
      $('file-input').click();
    } else if (key === 's') {
      event.preventDefault();
      saveSource();
    } else if (key === 'enter') {
      event.preventDefault();
      convertNow('shortcut');
    } else if (key === 'e') {
      event.preventDefault();
      exportHtml();
    }
  });

  window.addEventListener('beforeunload', saveState);

  // ——— 启动 ———

  restoreState();
  setFileName(state.fileName);
  refreshEditor();
  applyZoom();
  showTab('preview');
  convertNow('start');
})();
