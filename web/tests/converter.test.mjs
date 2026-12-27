// SPDX-License-Identifier: GPL-3.0-only
// 转换内核的单测，用 node 内置测试运行器：node --test web/tests/
import test from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const { convert } = require('../converter.js');

const doc = (body) => '\\documentclass{article}\n\\begin{document}\n' + body + '\n\\end{document}\n';

test('章节按层级编号，下级标题重新计数', () => {
  const out = convert(doc('\\section{开始}\n正文\n\\subsection{细节}\n\\subsubsection{更细}\n\\section{继续}'));
  assert.match(out.html, /<h2 id="sec-1"><span class="heading-number">1<\/span> 开始<\/h2>/);
  assert.match(out.html, /<h3 id="sec-1-1"><span class="heading-number">1\.1<\/span> 细节<\/h3>/);
  assert.match(out.html, /<h4 id="sec-1-1-1"><span class="heading-number">1\.1\.1<\/span> 更细<\/h4>/);
  assert.match(out.html, /<span class="heading-number">2<\/span> 继续/);
});

test('星号标题不编号，但仍出现在大纲里', () => {
  const out = convert(doc('\\section*{引言}\n文字'));
  assert.match(out.html, /<h2 id="sec-x">引言<\/h2>/);
  assert.equal(out.outline.length, 1);
  assert.equal(out.outline[0].label, '引言');
});

test('行内命令转成语义标签，特殊字符被转义', () => {
  const out = convert(doc('\\textbf{粗} \\emph{斜} \\texttt{code} 5\\% 与 a\\&b 与 <tag>'));
  assert.match(out.html, /<strong>粗<\/strong>/);
  assert.match(out.html, /<em>斜<\/em>/);
  assert.match(out.html, /<code>code<\/code>/);
  assert.match(out.html, /5% 与 a&amp;b 与 &lt;tag&gt;/);
});

test('行内与行间公式原样保留给 MathJax', () => {
  const out = convert(doc('行内 $a^2+b^2=c^2$ 结束。\n\n\\[ E = mc^2 \\]\n'));
  assert.match(out.html, /\$a\^2\+b\^2=c\^2\$/);
  assert.match(out.html, /\\\[E = mc\^2\\\]/);
});

test('嵌套列表保持层级', () => {
  const out = convert(doc('\\begin{itemize}\n\\item 一\n\\begin{enumerate}\n\\item 甲\n\\item 乙\n\\end{enumerate}\n\\item 二\n\\end{itemize}'));
  assert.match(out.html, /<ul><li><p>一<\/p>\s*<ol class="enumerate"><li><p>甲<\/p><\/li>/);
  assert.match(out.html, /<li><p>二<\/p><\/li><\/ul>/);
});

test('注释被去掉，\\% 保留', () => {
  const out = convert(doc('一行 % 注释内容\n50\\% 完成'));
  assert.doesNotMatch(out.html, /注释内容/);
  assert.match(out.html, /50% 完成/);
});

test('verbatim 内容不被转换', () => {
  const out = convert(doc('\\begin{verbatim}\n\\section{不是标题}\n$a$ & <b>\n\\end{verbatim}'));
  assert.match(out.html, /<pre class="code"><code>\\section\{不是标题\}\n\$a\$ &amp; &lt;b&gt;<\/code>/);
  assert.doesNotMatch(out.html, /<h2/);
});

test('图表编号与 \\ref 互相一致', () => {
  const src = doc(
    '\\begin{figure}\n\\centering\n\\includegraphics[width=0.5\\textwidth]{fig/a.png}\n' +
    '\\caption{结构}\n\\label{fig:one}\n\\end{figure}\n\n见\\ref{fig:one}。'
  );
  const out = convert(src);
  assert.match(out.html, /<figcaption><span class="caption-label">图 1<\/span>结构<\/figcaption>/);
  assert.match(out.html, /见图 1。/);
});

test('表格取列格式、分列分行', () => {
  const out = convert(doc('\\begin{table}\n\\caption{结果}\\label{tab:a}\n\\begin{tabular}{lcr}\n\\hline\n名称 & 数量 & 价格 \\\\\n甲 & 2 & 3.5 \\\\\n\\hline\n\\end{tabular}\n\\end{table}'));
  assert.match(out.html, /<table class="tabular" class="align-lcr">|<table class="tabular" class="align-lcr">/);
  assert.match(out.html, /<tr><th>名称<\/th><th>数量<\/th><th>价格<\/th><\/tr>/);
  assert.match(out.html, /<tr><td>甲<\/td><td>2<\/td><td>3.5<\/td><\/tr>/);
  assert.match(out.html, /表 1/);
});

test('未知命令给出提示且保留原文', () => {
  const out = convert(doc('\\unknowncmd{参数}'));
  assert.equal(out.warnings.length, 1);
  assert.match(out.warnings[0], /\\unknowncmd/);
  assert.match(out.html, /class="unsupported"/);
});

test('未定义标签的引用给出提示', () => {
  const out = convert(doc('见\\ref{没有这个标签}'));
  assert.ok(out.warnings.some((w) => w.includes('没有这个标签')));
  assert.match(out.html, /\?\?/);
});

test('表目录与图目录按顺序列出', () => {
  const src = doc('\\listoffigures\n\\begin{figure}\\includegraphics{a.png}\\caption{一}\\end{figure}\n\\begin{figure}\\includegraphics{b.png}\\caption{二}\\end{figure}');
  const out = convert(src);
  assert.match(out.html, /<nav class="toc"><ul><li><a href="#figure-1">图 1 一<\/a><\/li><li><a href="#figure-2">图 2 二<\/a><\/li><\/ul><\/nav>/);
});

test('标题块使用导言区的 title/author/date', () => {
  const src = '\\title{演示文稿}\n\\author{某人}\n\\date{2026 年}\n\\begin{document}\n\\maketitle\n\\end{document}';
  const out = convert(src);
  assert.match(out.html, /<h1 class="doc-title">演示文稿<\/h1>/);
  assert.match(out.html, /<p class="doc-author">某人<\/p>/);
  assert.match(out.html, /<p class="doc-date">2026 年<\/p>/);
});

test('脚注生成引用与列表', () => {
  const out = convert(doc('正文\\footnote{注一}'));
  assert.match(out.html, /<a href="#fn-1" id="fnref-1">1<\/a>/);
  assert.match(out.html, /<section class="footnotes"><ol><li id="fn-1">注一<\/li><\/ol><\/section>/);
});
