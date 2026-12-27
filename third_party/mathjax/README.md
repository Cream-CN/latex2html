MathJax 本地资源
================

本目录只保存离线公式预览需要的两个文件：

- `tex-svg.js`：MathJax 3.2.2 的 `es5/tex-svg.js`，把 TeX 公式渲染为内联 SVG，不额外请求字体文件。
- `LICENSE`：MathJax 3 的 Apache License 2.0 原文，来自上游发布包根目录。

来源与校验：

- 软件包：`mathjax@3.2.2`
- 压缩包地址：`https://registry.npmjs.org/mathjax/-/mathjax-3.2.2.tgz`（也可从 npmmirror 同名地址下载）
- npm `dist.integrity`：`sha512-Bt+SSVU8eBG27zChVewOicYs7Xsdt40qm4+UpHyX7k0/O9NliPc+x77k1/FEsPsjKPZGJvtRZM1vO+geW0OhGw==`
- `tex-svg.js` 字节数：`2108580`
- `tex-svg.js` SHA-256：`d4295dc33744836935c1399feece5159577b34c5c8ffb9f1c6324cd82e03a882`

更新方式：运行 `python3 scripts/fetch_mathjax.py <新版本号>`，脚本会校验 npm SRI 哈希后覆盖这两个文件。升级后应同时核对 `THIRD_PARTY_NOTICES.md` 中的版本号和校验值。
