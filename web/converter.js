// SPDX-License-Identifier: GPL-3.0-only
// 浏览器内的 LaTeX 子集转换：把常见写法转成语义化 HTML，公式留给 MathJax 渲染。
// 只依赖标准 ECMAScript，可以在 node 里直接单测（见 web/tests/converter.test.mjs）。

(function (root, factory) {
  if (typeof module === 'object' && module.exports) {
    module.exports = factory();
  } else {
    root.LaTeXDoc = factory();
  }
})(typeof self !== 'undefined' ? self : this, function () {
  'use strict';

  const HEADINGS = {
    chapter: 1,
    section: 2,
    subsection: 3,
    subsubsection: 4,
    paragraph: 5,
  };

  const INLINE_WRAPPERS = {
    textbf: 'strong',
    textit: 'em',
    emph: 'em',
    textsl: 'em',
    textsc: 'span class="smallcaps"',
    texttt: 'code',
    underline: 'u',
    textsuperscript: 'sup',
    textsubscript: 'sub',
  };

  const BLOCK_ENVIRONMENTS = new Set([
    'itemize',
    'enumerate',
    'description',
    'quote',
    'quotation',
    'center',
    'flushleft',
    'flushright',
    'abstract',
    'verse',
    'figure',
    'figure*',
    'table',
    'table*',
    'tabular',
    'equation',
    'equation*',
    'align',
    'align*',
    'gather',
    'gather*',
    'displaymath',
    'verbatim',
    'lstlisting',
    'thebibliography',
  ]);

  function escapeHtml(text) {
    return String(text)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;');
  }

  function reEscape(text) {
    return text.replace(/[*+?^${}()|[\]\\]/g, '\\$&');
  }

  // 去掉注释：未转义 % 之后到行尾的内容。verbatim 里不处理，由调用方分段。
  function stripComments(text) {
    let out = '';
    for (let i = 0; i < text.length; i++) {
      const ch = text[i];
      if (ch === '\\') {
        out += ch + (text[i + 1] || '');
        i++;
        continue;
      }
      if (ch === '%') {
        while (i < text.length && text[i] !== '\n') i++;
        out += '\n';
        continue;
      }
      out += ch;
    }
    return out;
  }

  // 从 open（指向 {）开始读一个花括号组，返回内容与结束位置。
  function readBraced(text, open) {
    if (text[open] !== '{') return null;
    let depth = 0;
    for (let i = open; i < text.length; i++) {
      const ch = text[i];
      if (ch === '\\') {
        i++;
        continue;
      }
      if (ch === '{') depth++;
      else if (ch === '}') {
        depth--;
        if (depth === 0) return { content: text.slice(open + 1, i), end: i + 1 };
      }
    }
    return null;
  }

  function readOptional(text, at) {
    let i = at;
    while (i < text.length && /[ \t]/.test(text[i])) i++;
    if (text[i] !== '[') return { content: '', end: at };
    let depth = 0;
    for (let j = i; j < text.length; j++) {
      if (text[j] === '[') depth++;
      else if (text[j] === ']') {
        depth--;
        if (depth === 0) return { content: text.slice(i + 1, j), end: j + 1 };
      }
    }
    return { content: '', end: at };
  }

  function readEnvironment(text, from, env) {
    let depth = 1;
    const begin = new RegExp('\\\\begin\\{' + reEscape(env) + '\\}', 'g');
    const end = new RegExp('\\\\end\\{' + reEscape(env) + '\\}', 'g');
    let pos = from;
    for (;;) {
      begin.lastIndex = pos;
      end.lastIndex = pos;
      const b = begin.exec(text);
      const e = end.exec(text);
      if (!e) return null;
      if (b && b.index < e.index) {
        depth++;
        pos = b.index + b[0].length;
        continue;
      }
      depth--;
      if (depth === 0) {
        return { content: text.slice(from, e.index), end: e.index + e[0].length };
      }
      pos = e.index + e[0].length;
    }
  }

  function parseMeta(preamble) {
    const meta = { title: '', author: '', date: '' };
    for (const key of Object.keys(meta)) {
      const m = preamble.match(new RegExp('\\\\' + key + '\\s*\\{'));
      if (m) {
        const read = readBraced(preamble, m.index + m[0].length - 1);
        if (read) meta[key] = read.content.trim();
      }
    }
    return meta;
  }

  // 把正文切成块：标题、环境、独立公式、普通段落。
  // 按游标扫描而不是逐行，这样 \item 一 \begin{enumerate} 写在同一条上也认得出来。
  function splitBlocks(body, warnings) {
    const blocks = [];
    let i = 0;
    let paraStart = -1;

    const flushPara = (end) => {
      if (paraStart < 0) return;
      const text = body.slice(paraStart, end).trim();
      if (text) blocks.push({ kind: 'para', text });
      paraStart = -1;
    };

    const atLineStart = (pos) => {
      let k = pos - 1;
      while (k >= 0 && /[ \t]/.test(body[k])) k--;
      return k < 0 || body[k] === '\n';
    };

    while (i < body.length) {
      const ch = body[i];

      if (ch === '\n') {
        // 空行结束当前段落
        let j = i + 1;
        while (j < body.length && /[ \t]/.test(body[j])) j++;
        if (j >= body.length || body[j] === '\n') {
          flushPara(i);
          i = j + 1;
          continue;
        }
        i++;
        continue;
      }

      if (ch === '\\') {
        const rest = body.slice(i);

        const envMatch = rest.match(/^\\begin\{([A-Za-z*]+)\}/);
        if (envMatch && BLOCK_ENVIRONMENTS.has(envMatch[1])) {
          const env = envMatch[1];
          const from = i + envMatch[0].length;
          const read = readEnvironment(body, from, env);
          if (!read) {
            warnings.push('环境 \\begin{' + env + '} 没有找到对应的 \\end，已按普通文本处理。');
            if (paraStart < 0) paraStart = i;
            i += envMatch[0].length;
            continue;
          }
          flushPara(i);
          blocks.push({ kind: 'env', name: env, content: read.content, arg: '' });
          i = read.end;
          continue;
        }

        if (rest.startsWith('\\maketitle') && atLineStart(i)) {
          flushPara(i);
          blocks.push({ kind: 'maketitle' });
          i += '\\maketitle'.length;
          continue;
        }

        const tocMatch = rest.match(/^\\(tableofcontents|listoffigures|listoftables)\b/);
        if (tocMatch && atLineStart(i)) {
          flushPara(i);
          blocks.push({ kind: 'toc', which: tocMatch[1] });
          i += tocMatch[0].length;
          continue;
        }

        if (atLineStart(i)) {
          const heading = parseHeading(body, i);
          if (heading) {
            flushPara(i);
            blocks.push(heading);
            i = heading.end;
            continue;
          }
        }

        const display = readDisplayMath(body, i);
        if (display) {
          flushPara(i);
          blocks.push({ kind: 'math', text: display.content });
          i = display.end;
          continue;
        }

        // 其他命令属于正文，跳过控制序列避免误判
        const ctrl = rest.match(/^\\[A-Za-z]+\*?|^\\./);
        if (paraStart < 0) paraStart = i;
        i += ctrl ? ctrl[0].length : 1;
        continue;
      }

      if (paraStart < 0) paraStart = i;
      i++;
    }
    flushPara(body.length);
    return blocks;
  }

  function parseHeading(body, at, line) {
    const m = body.slice(at).match(/^\\(chapter|section|subsection|subsubsection|paragraph)\*?/);
    if (!m) return null;
    const name = m[1];
    let pos = at + m[0].length;
    const star = m[0].slice(-1) === '*';
    const opt = readOptional(body, pos);
    pos = opt.end;
    const arg = readBraced(body, pos);
    if (!arg) return null;
    return {
      kind: 'heading',
      level: HEADINGS[name],
      starred: star,
      title: arg.content.trim(),
      end: arg.end,
    };
  }

  function readDisplayMath(body, at) {
    let i = at;
    while (i < body.length && /[ \t\n]/.test(body[i])) i++;
    let closer;
    let start;
    if (body.startsWith('\\[', i)) {
      closer = '\\]';
      start = i + 2;
    } else if (body.startsWith('$$', i)) {
      closer = '$$';
      start = i + 2;
    } else {
      return null;
    }
    const end = body.indexOf(closer, start);
    if (end < 0) return null;
    return { content: body.slice(start, end), end: end + closer.length };
  }

  // 编号：标题、图表、公式。顺带收集 \label，供 \ref 使用。
  function numberBlocks(blocks) {
    const counters = {
      chapter: 0,
      section: 0,
      subsection: 0,
      subsubsection: 0,
      paragraph: 0,
      figure: 0,
      table: 0,
      equation: 0,
    };
    const labels = new Map();

    for (const block of blocks) {
      if (block.kind === 'heading' && !block.starred) {
        counters[block.levelName || levelName(block.level)] += 1;
        const name = levelName(block.level);
        // 下级标题归零
        for (const key of Object.keys(counters)) {
          if (HEADINGS[key] > block.level) counters[key] = 0;
        }
        block.num = headingNumber(block, counters, name);
      }
      if (block.kind === 'env') {
        const kind = figureKind(block.name);
        if (kind === 'figure') {
          counters.figure += 1;
          block.num = String(counters.figure);
          block.labelPrefix = '图 ';
        } else if (kind === 'table') {
          counters.table += 1;
          block.num = String(counters.table);
          block.labelPrefix = '表 ';
        } else if (kind === 'equation') {
          counters.equation += 1;
          block.num = String(counters.equation);
          block.labelPrefix = '式 ';
        }
      }
      if (block.kind === 'math' && block.numbered) {
        counters.equation += 1;
        block.num = String(counters.equation);
      }
      // 收集本块内的 label
      const source = blockSource(block);
      if (source && block.num) {
        for (const m of source.matchAll(/\\label\{([^{}]+)\}/g)) {
          labels.set(m[1].trim(), { text: block.labelPrefix ? block.labelPrefix + block.num : block.num });
        }
      }
      if (block.kind === 'heading' && block.num) {
        const title = block.title;
        for (const m of title.matchAll(/\\label\{([^{}]+)\}/g)) {
          labels.set(m[1].trim(), { text: block.num });
        }
        if (block.label) labels.set(block.label, { text: block.num });
      }
    }
    return labels;
  }

  function levelName(level) {
    for (const key of Object.keys(HEADINGS)) {
      if (HEADINGS[key] === level) return key;
    }
    return 'section';
  }

  function headingNumber(block, counters, name) {
    const parts = [];
    if (counters.chapter > 0) parts.push(counters.chapter);
    if (name === 'chapter') return parts.join('.');
    parts.push(counters.section);
    if (block.level >= 3) parts.push(counters.subsection);
    if (block.level >= 4) parts.push(counters.subsubsection);
    if (block.level >= 5) parts.push(counters.paragraph);
    return parts.join('.');
  }

  function figureKind(name) {
    if (name === 'figure' || name === 'figure*') return 'figure';
    if (name === 'table' || name === 'table*') return 'table';
    if (name === 'equation' || name === 'align' || name === 'gather' || name === 'displaymath') return 'equation';
    if (name === 'equation*' || name === 'align*' || name === 'gather*') return 'equation-star';
    return null;
  }

  function blockSource(block) {
    if (block.kind === 'env') return block.content;
    if (block.kind === 'heading') return block.title;
    if (block.kind === 'para') return block.text;
    if (block.kind === 'math') return block.text;
    return '';
  }

  // ——— 行内转换 ———

  function inline(source, ctx) {
    const text = String(source);
    let out = '';
    let i = 0;
    let literal = '';

    const flushLiteral = () => {
      if (literal) {
        out += applyTextFixes(escapeHtml(literal));
        literal = '';
      }
    };

    while (i < text.length) {
      const ch = text[i];

      if (ch === '$') {
        flushLiteral();
        const double = text[i + 1] === '$';
        const closer = double ? '$$' : '$';
        const start = i + closer.length;
        const end = findMathEnd(text, start, closer);
        if (end < 0) {
          out += escapeHtml(closer);
          i += closer.length;
          continue;
        }
        const body = text.slice(start, end);
        out += double ? '$$' + escapeHtml(body) + '$$' : '$' + escapeHtml(body) + '$';
        i = end + closer.length;
        continue;
      }

      if (ch === '\\') {
        flushLiteral();
        const parsed = readControl(text, i);
        if (!parsed) {
          out += '\\\\';
          i += 1;
          continue;
        }
        const rendered = renderControl(parsed, ctx);
        out += rendered.html;
        i = parsed.end;
        continue;
      }

      if (ch === '~') {
        literal += '\u00a0';
        i++;
        continue;
      }

      literal += ch;
      i++;
    }
    flushLiteral();
    return out;
  }

  function findMathEnd(text, start, closer) {
    for (let i = start; i < text.length; i++) {
      if (text[i] === '\\') {
        i++;
        continue;
      }
      if (text.startsWith(closer, i)) return i;
    }
    return -1;
  }

  function readControl(text, at) {
    if (text[at] !== '\\') return null;
    const two = text[at + 1];
    if (!two) return null;
    if (two === '\\') {
      // \\ 或 \\[2pt]
      let end = at + 2;
      const opt = readOptional(text, end);
      if (opt.end !== end) end = opt.end;
      return { name: '\\', arg: '', end };
    }
    if (!/[A-Za-z]/.test(two)) {
      return { name: two, arg: '', end: at + 2 };
    }
    let end = at + 1;
    while (end < text.length && /[A-Za-z]/.test(text[end])) end++;
    let name = text.slice(at + 1, end);
    if (text[end] === '*') {
      name += '*';
      end++;
    }
    // 参数
    const args = [];
    let pos = end;
    const opt = readOptional(text, pos);
    let optional = null;
    if (opt.end !== pos) {
      optional = opt.content;
      pos = opt.end;
    }
    for (let k = 0; k < 2; k++) {
      const braced = readBraced(text, pos);
      if (!braced) break;
      args.push(braced.content);
      pos = braced.end;
    }
    return { name, optional, args, end: pos };
  }

  function renderControl(parsed, ctx) {
    const name = parsed.name;
    if (name === '\\') return { html: '<br>' };

    if (name === 'newline' || name === 'linebreak') return { html: '<br>' };
    if (name === 'par' || name === 'noindent' || name === 'centering') return { html: '' };
    if (name === 'quad' || name === 'qquad' || name === ' ' || name === ',' || name === ';') return { html: ' ' };
    if (name === 'LaTeX') return { html: 'LaTeX' };
    if (name === 'TeX') return { html: 'TeX' };

    const escaped = { '&': '&amp;', '%': '%', '$': '$', '#': '#', '_': '_', '{': '{', '}': '}', ' ': ' ' };
    if (escaped[name]) return { html: escaped[name] };
    if (name === 'textbackslash') return { html: '\\' };

    if (INLINE_WRAPPERS[name]) {
      const inner = inline(parsed.args[0] || '', ctx);
      const tag = INLINE_WRAPPERS[name];
      if (tag.includes(' ')) {
        const [element, attr] = tag.split(' ');
        return { html: '<' + element + ' ' + attr + '>' + inner + '</' + element + '>' };
      }
      return { html: '<' + tag + '>' + inner + '</' + tag + '>' };
    }

    if (name === 'href') {
      const url = (parsed.args[0] || '').trim();
      const label = inline(parsed.args[1] || url, ctx);
      return { html: '<a href="' + escapeHtml(url) + '">' + label + '</a>' };
    }
    if (name === 'url') {
      const url = (parsed.args[0] || '').trim();
      return { html: '<a href="' + escapeHtml(url) + '">' + escapeHtml(url) + '</a>' };
    }
    if (name === 'footnote') {
      ctx.footnotes.push(inline(parsed.args[0] || '', ctx));
      const n = ctx.footnotes.length;
      return { html: '<sup class="footnote-ref"><a href="#fn-' + n + '" id="fnref-' + n + '">' + n + '</a></sup>' };
    }
    if (name === 'label') {
      const key = (parsed.args[0] || '').trim();
      const known = ctx.labels.get(key);
      if (!known) ctx.labels.set(key, { text: '' });
      return { html: '<span class="anchor" id="lbl-' + escapeHtml(key) + '"></span>' };
    }
    if (name === 'ref' || name === 'eqref' || name === 'autoref' || name === 'pageref') {
      const key = (parsed.args[0] || '').trim();
      const entry = ctx.labels.get(key);
      if (!entry || !entry.text) {
        ctx.warnings.push('\\' + name + '{' + key + '} 引用了未定义的标签，已留空。');
        return { html: '<span class="missing-ref">??</span>' };
      }
      const text = entry.text;
      if (name === 'eqref') return { html: '(' + escapeHtml(text.replace(/^式 /, '')) + ')' };
      if (name === 'autoref') return { html: escapeHtml(text) };
      return { html: escapeHtml(text) };
    }
    if (name === 'includegraphics') {
      const path = (parsed.args[0] || '').trim();
      const width = parsed.optional && /width\s*=/.test(parsed.optional) ? parsed.optional : '';
      const style = width ? ' style="width:' + escapeHtml(width.replace(/^.*width\s*=\s*/, '')) + '"' : '';
      if (!path) {
        ctx.warnings.push('\\includegraphics 没有写出文件名。');
        return { html: '' };
      }
      return { html: '<img src="' + escapeHtml(path) + '" alt="' + escapeHtml(path) + '"' + style + '>' };
    }
    if (name === 'caption' || name === 'item' || name === 'hline' || name === 'maketitle') {
      return { html: '' };
    }

    ctx.warnings.push('暂不支持命令 \\' + name + '，已按原样保留。');
    const raw = '\\' + name + (parsed.args.length ? '{' + parsed.args.join('}{') + '}' : '');
    return { html: '<span class="unsupported">' + escapeHtml(raw) + '</span>' };
  }

  function applyTextFixes(text) {
    return text
      .replace(/---/g, '\u2014')
      .replace(/--/g, '\u2013')
      .replace(/``/g, '\u201c')
      .replace(/''/g, '\u201d');
  }

  // ——— 块级渲染 ———

  function renderBlocks(blocks, ctx) {
    const parts = [];
    for (const block of blocks) {
      parts.push(renderBlock(block, ctx));
    }
    return parts.filter(Boolean).join('\n');
  }

  function renderBlock(block, ctx) {
    switch (block.kind) {
      case 'heading': {
        const level = Math.min(block.level, 6);
        const number = block.num ? '<span class="heading-number">' + escapeHtml(block.num) + '</span> ' : '';
        const id = 'sec-' + (block.num || 'x').replace(/\./g, '-');
        return '<h' + level + ' id="' + id + '">' + number + inline(block.title, ctx) + '</h' + level + '>';
      }
      case 'para':
        return '<p>' + inline(block.text, ctx) + '</p>';
      case 'maketitle':
        return renderTitle(ctx);
      case 'toc':
        return renderToc(ctx, block.which);
      case 'math': {
        const number = block.num ? '<div class="equation-number">(' + escapeHtml(block.num) + ')</div>' : '';
        return '<div class="math-block">\\[' + escapeHtml(block.text.trim()) + '\\]' + number + '</div>';
      }
      case 'env':
        return renderEnvironment(block, ctx);
      default:
        return '';
    }
  }

  function renderTitle(ctx) {
    const meta = ctx.meta;
    const parts = ['<header class="title-block">'];
    if (meta.title) parts.push('<h1 class="doc-title">' + inline(meta.title, ctx) + '</h1>');
    if (meta.author) parts.push('<p class="doc-author">' + inline(meta.author, ctx) + '</p>');
    if (meta.date) parts.push('<p class="doc-date">' + inline(meta.date, ctx) + '</p>');
    parts.push('</header>');
    return parts.join('');
  }

  function renderToc(ctx, which) {
    if (which === 'listoffigures' || which === 'listoftables') {
      const kind = which === 'listoffigures' ? 'figure' : 'table';
      const items = ctx.tocEntries.filter((e) => e.kind === kind);
      if (!items.length) return '';
      const list = items
        .map((e) => '<li><a href="#' + e.id + '">' + escapeHtml(e.label) + '</a></li>')
        .join('');
      return '<nav class="toc"><ul>' + list + '</ul></nav>';
    }
    const items = ctx.tocEntries.filter((e) => e.kind === 'heading');
    if (!items.length) return '';
    const list = items
      .map((e) => '<li class="toc-level-' + e.level + '"><a href="#' + e.id + '">' + escapeHtml(e.label) + '</a></li>')
      .join('');
    return '<nav class="toc">' + list + '</nav>';
  }

  function renderEnvironment(block, ctx) {
    const name = block.name;
    switch (name) {
      case 'itemize':
        return renderList(block, ctx, 'ul');
      case 'enumerate':
        return renderList(block, ctx, 'ol');
      case 'description':
        return renderDescription(block, ctx);
      case 'quote':
      case 'quotation':
        return '<blockquote>' + renderBlocks(splitBlocks(block.content, ctx.warnings), ctx) + '</blockquote>';
      case 'verse':
        return '<div class="verse">' + inline(block.content, ctx).replace(/\n/g, '<br>') + '</div>';
      case 'center':
        return '<div class="center">' + renderBlocks(splitBlocks(block.content, ctx.warnings), ctx) + '</div>';
      case 'flushleft':
        return '<div class="flushleft">' + renderBlocks(splitBlocks(block.content, ctx.warnings), ctx) + '</div>';
      case 'flushright':
        return '<div class="flushright">' + renderBlocks(splitBlocks(block.content, ctx.warnings), ctx) + '</div>';
      case 'abstract':
        return '<section class="abstract"><h2>摘要</h2>' +
          renderBlocks(splitBlocks(block.content, ctx.warnings), ctx) + '</section>';
      case 'verbatim':
      case 'lstlisting':
        return '<pre class="code"><code>' + escapeHtml(block.content.replace(/^\n/, '').replace(/\n$/, '')) + '</code></pre>';
      case 'tabular':
        return renderTabular(block, ctx);
      case 'figure':
      case 'figure*':
        return renderFigure(block, ctx);
      case 'table':
      case 'table*':
        return renderTableFloat(block, ctx);
      case 'equation':
      case 'equation*':
      case 'align':
      case 'align*':
      case 'gather':
      case 'gather*':
      case 'displaymath': {
        const numbered = block.num && !name.endsWith('*');
        const inner = block.content.replace(/\\label\{[^{}]*\}/g, '').trim();
        const number = numbered ? '<div class="equation-number">(' + escapeHtml(block.num) + ')</div>' : '';
        const anchor = block.num ? ' id="' + 'eq-' + block.num + '"' : '';
        return '<div class="math-block"' + anchor + '>\\[' + escapeHtml(inner) + '\\]' + number + '</div>';
      }
      case 'thebibliography':
        return '<section class="bibliography">' +
          renderBlocks(splitBlocks(block.content, ctx.warnings), ctx) + '</section>';
      default:
        ctx.warnings.push('暂不支持环境 ' + name + '，已按段落处理。');
        return renderBlocks(splitBlocks(block.content, ctx.warnings), ctx);
    }
  }

  function renderList(block, ctx, tag) {
    const items = splitItems(block.content);
    const parts = [];
    for (const item of items) {
      const content = item.content.trim();
      if (!content) continue;
      const nested = splitBlocks(content, ctx.warnings);
      parts.push('<li>' + renderBlocks(nested, ctx) + '</li>');
    }
    const cls = block.name === 'enumerate' ? ' class="enumerate"' : '';
    return '<' + tag + cls + '>' + parts.join('') + '</' + tag + '>';
  }

  function renderDescription(block, ctx) {
    const items = splitItems(block.content);
    const parts = [];
    for (const item of items) {
      const content = item.content.trim();
      if (!content) continue;
      const term = item.label ? inline(item.label, ctx) : '';
      parts.push('<dt>' + term + '</dt><dd>' + renderBlocks(splitBlocks(content, ctx.warnings), ctx) + '</dd>');
    }
    return '<dl class="description">' + parts.join('') + '</dl>';
  }

  // 切分 \item：遇到嵌套环境整段跳过，避免把子列表的 item 当成本层兄弟。
  function splitItems(content) {
    const marks = [];
    let i = 0;
    while (i < content.length) {
      if (content.startsWith('\\begin{', i)) {
        const m = content.slice(i).match(/^\\begin\{([A-Za-z*]+)\}/);
        if (m) {
          const read = readEnvironment(content, i + m[0].length, m[1]);
          if (read) {
            i = read.end;
            continue;
          }
        }
      }
      if (content.startsWith('\\item', i) && !/[A-Za-z]/.test(content[i + 5] || '')) {
        let j = i + 5;
        while (j < content.length && /[ \t\n]/.test(content[j])) j++;
        let label = '';
        if (content[j] === '[') {
          const opt = readOptional(content, j);
          label = opt.content;
          j = opt.end;
        }
        marks.push({ tokenStart: i, start: j, label });
        i = j;
        continue;
      }
      if (content[i] === '{') {
        const braced = readBraced(content, i);
        if (braced) {
          i = braced.end;
          continue;
        }
      }
      i++;
    }
    if (!marks.length) return [];
    const items = [];
    for (let k = 0; k < marks.length; k++) {
      const end = k + 1 < marks.length ? marks[k + 1].tokenStart : content.length;
      items.push({ label: marks[k].label, content: content.slice(marks[k].start, end) });
    }
    return items;
  }

  function renderTabular(block, ctx) {
    let content = block.content;
    let align = (block.arg || '').replace(/[^lcrp]/g, '');
    // tabular 的列格式写在 \begin{tabular} 之后，会作为内容开头出现
    const spec = content.match(/^[ \t]*\{([^{}]*)\}/);
    if (spec) {
      align = spec[1].replace(/[^lcrp]/g, '');
      content = content.slice(spec[0].length);
    }
    const body = content.replace(/\\(hline|toprule|midrule|bottomrule|centering)\b/g, '');
    const rows = body.split(/\\\\/);
    const out = [];
    for (const row of rows) {
      const raw = row.trim();
      if (!raw) continue;
      const cells = raw.split('&').map((cell) => cell.trim());
      const tag = out.length === 0 ? 'th' : 'td';
      out.push('<tr>' + cells.map((cell) => '<' + tag + '>' + inline(cell, ctx) + '</' + tag + '>').join('') + '</tr>');
    }
    const cls = align ? ' class="align-' + escapeHtml(align) + '"' : '';
    return '<table class="tabular"' + cls + '><tbody>' + out.join('') + '</tbody></table>';
  }

  function renderFigure(block, ctx) {
    const content = block.content;
    const caption = readEnvCommand(content, 'caption');
    const label = readEnvCommand(content, 'label');
    const images = [];
    const re = /\\includegraphics\s*(\[[^\]]*\])?\s*\{([^{}]+)\}/g;
    let m;
    while ((m = re.exec(content)) !== null) {
      const opt = m[1] || '';
      const widthMatch = opt.match(/width\s*=\s*([^,\]]+)/);
      const width = widthMatch ? widthMatch[1].trim() : '';
      const style = width ? ' style="width:' + escapeHtml(width) + '"' : '';
      images.push('<img src="' + escapeHtml(m[2].trim()) + '" alt="' + escapeHtml(m[2].trim()) + '"' + style + '>');
    }
    if (!images.length) {
      ctx.warnings.push('figure 环境里没有 \\includegraphics，已跳过图片。');
    }
    const id = block.num ? 'figure-' + block.num : 'figure-x';
    const cap = caption
      ? '<figcaption><span class="caption-label">图 ' + escapeHtml(block.num || '') + '</span>' +
        inline(caption, ctx) + '</figcaption>'
      : '';
    if (label) ctx.labels.set(label.trim(), { text: '图 ' + (block.num || '') });
    return '<figure id="' + id + '">' + images.join('') + cap + '</figure>';
  }

  function renderTableFloat(block, ctx) {
    const content = block.content;
    const caption = readEnvCommand(content, 'caption');
    const label = readEnvCommand(content, 'label');
    const tabMatch = content.match(/\\begin\{tabular\}(?:\{([^{}]*)\})?([\s\S]*?)\\end\{tabular\}/);
    let table = '';
    if (tabMatch) {
      table = renderTabular({ kind: 'env', name: 'tabular', content: tabMatch[2], arg: tabMatch[1] || '' }, ctx);
    } else {
      ctx.warnings.push('table 环境里没有 tabular，已按段落处理。');
      table = renderBlocks(splitBlocks(content, ctx.warnings), ctx);
    }
    const id = block.num ? 'table-' + block.num : 'table-x';
    const cap = caption
      ? '<caption><span class="caption-label">表 ' + escapeHtml(block.num || '') + '</span>' +
        inline(caption, ctx) + '</caption>'
      : '';
    if (label) ctx.labels.set(label.trim(), { text: '表 ' + (block.num || '') });
    return '<table class="float-table" id="' + id + '">' + cap + '<tbody><tr><td>' + table + '</td></tr></tbody></table>';
  }

  function readEnvCommand(content, name) {
    const re = new RegExp('\\\\' + name + '\\s*\\{');
    const m = content.match(re);
    if (!m) return '';
    const open = m.index + m[0].length - 1;
    const read = readBraced(content, open);
    return read ? read.content : '';
  }

  function plainText(source) {
    return String(source)
      .replace(/\\[A-Za-z]+\*?(\[[^\]]*\])?(\{[^{}]*\})?/g, '')
      .replace(/[${}\\]/g, '')
      .replace(/\s+/g, ' ')
      .trim();
  }

  // ——— 入口 ———

  function convert(source, options) {
    const opts = options || {};
    const warnings = [];
    const raw = String(source == null ? '' : source).replace(/\r\n?/g, '\n');

    let preamble = raw;
    let body = raw;
    const begin = raw.indexOf('\\begin{document}');
    if (begin >= 0) {
      preamble = raw.slice(0, begin);
      body = raw.slice(begin + '\\begin{document}'.length);
      const end = body.lastIndexOf('\\end{document}');
      if (end >= 0) body = body.slice(0, end);
    }

    const meta = parseMeta(preamble);
    body = stripComments(body);

    const blocks = splitBlocks(body, warnings);
    // 单独成行的 $$ 公式在 splitBlocks 里已识别；补一次编号信息
    for (const block of blocks) {
      if (block.kind === 'math') block.numbered = false;
    }
    const labels = numberBlocks(blocks);

    // 先建立目录条目，供 \tableofcontents 使用
    const ctx = {
      meta,
      warnings,
      labels,
      footnotes: [],
      tocEntries: [],
      options: opts,
    };
    collectToc(blocks, ctx);

    const html = renderBlocks(blocks, ctx);

    let footnotes = '';
    if (ctx.footnotes.length) {
      footnotes = '<section class="footnotes"><ol>' +
        ctx.footnotes.map((item, index) => '<li id="fn-' + (index + 1) + '">' + item + '</li>').join('') +
        '</ol></section>';
    }

    return {
      html: html + (footnotes ? '\n' + footnotes : ''),
      warnings,
      meta,
      stats: {
        headings: blocks.filter((b) => b.kind === 'heading').length,
        figures: blocks.filter((b) => b.kind === 'env' && figureKind(b.name) === 'figure').length,
        tables: blocks.filter((b) => b.kind === 'env' && figureKind(b.name) === 'table').length,
        equations: blocks.filter((b) => b.kind === 'env' && (figureKind(b.name) === 'equation')).length,
        paragraphs: blocks.filter((b) => b.kind === 'para').length,
      },
      outline: ctx.tocEntries.filter((e) => e.kind === 'heading'),
    };
  }

  function collectToc(blocks, ctx) {
    const headings = [];
    const floats = [];
    for (const block of blocks) {
      if (block.kind === 'heading') {
        headings.push({
          kind: 'heading',
          level: block.level,
          id: 'sec-' + (block.num || 'x').replace(/\./g, '-'),
          label: (block.num ? block.num + ' ' : '') + plainText(block.title),
        });
      }
      if (block.kind === 'env' && figureKind(block.name) === 'figure') {
        floats.push({ kind: 'figure', id: 'figure-' + block.num, label: '图 ' + block.num + ' ' + plainText(readEnvCommand(block.content, 'caption')) });
      }
      if (block.kind === 'env' && figureKind(block.name) === 'table') {
        floats.push({ kind: 'table', id: 'table-' + block.num, label: '表 ' + block.num + ' ' + plainText(readEnvCommand(block.content, 'caption')) });
      }
    }
    ctx.tocEntries = headings.concat(floats);
  }

  function parseDocument(source, options) {
    return convert(source, options);
  }

  return { convert, escapeHtml, splitBlocks, stripComments, plainText, parseDocument };
});
