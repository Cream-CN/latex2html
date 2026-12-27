#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""网页版自检：起本地静态服务，用无头 chromium 打开页面，检查转换、预览与布局，最后截图。

用法：python3 scripts/check_web.py [--screenshot 路径]
成功时打印 WEB_CHECK_OK 并返回 0。
"""

import argparse
import http.server
import os
import socketserver
import sys
import threading
import time

from playwright.sync_api import sync_playwright

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WEB_DIR = os.path.join(ROOT, "web")


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=WEB_DIR, **kwargs)

    def log_message(self, fmt, *args):
        pass


def serve():
    socketserver.TCPServer.allow_reuse_address = True
    httpd = socketserver.TCPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    return httpd, httpd.server_address[1]


def fail(message):
    print("WEB_CHECK_FAIL " + message)
    sys.exit(1)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--screenshot", default=os.path.join(ROOT, "build-web", "web-ui.png"))
    parser.add_argument("--headed", action="store_true")
    args = parser.parse_args()

    if not os.path.exists(os.path.join(WEB_DIR, "vendor/mathjax/tex-svg.js")):
        fail("缺少 web/vendor/mathjax/tex-svg.js，先运行 bash scripts/prepare_web.sh")

    httpd, port = serve()
    url = "http://127.0.0.1:%d/index.html" % port
    errors = []

    with sync_playwright() as p:
        browser = p.chromium.launch(
            headless=not args.headed,
            executable_path="/usr/local/bin/chromium",
            args=["--no-sandbox", "--disable-gpu"],
        )
        page = browser.new_page(viewport={"width": 1440, "height": 900})
        page.on("console", lambda msg: errors.append("console: " + msg.text) if msg.type == "error" else None)
        page.on("pageerror", lambda exc: errors.append("pageerror: " + str(exc)))

        page.goto(url, wait_until="load")

        # 编辑区有内容、行号数量与源码行数一致
        lines = page.eval_on_selector("#source", "el => el.value.split('\\n').length")
        gutter = page.eval_on_selector("#gutter", "el => el.textContent.trim().split('\\n').length")
        if lines != gutter:
            fail("行号数量 %d 与源码行数 %d 不一致" % (gutter, lines))

        # 三栏与三张提示卡都在
        for selector, name in [
            (".panel-left", "左栏"),
            (".panel-center", "中栏"),
            (".panel-right", "右栏"),
            (".cards .card:nth-child(3)", "第三张提示卡"),
        ]:
            if page.locator(selector).count() == 0:
                fail("缺少" + name)
            box = page.locator(selector).first.bounding_box()
            if not box or box["width"] < 40:
                fail(name + "宽度异常")

        # 状态栏显示转换完成
        page.wait_for_selector("#status")
        for _ in range(40):
            text = page.inner_text("#status")
            if "转换完成" in text or "有" in text:
                break
            time.sleep(0.25)
        else:
            fail("状态栏没有显示转换完成：" + page.inner_text("#status"))

        # 预览里出现正文段落与 MathJax 生成的 SVG
        frame = page.frame_locator("#preview")
        frame.locator("p").first.wait_for(timeout=15000)
        svg_count = 0
        for _ in range(40):
            svg_count = frame.locator("mjx-container svg").count()
            if svg_count > 0:
                break
            time.sleep(0.25)
        if svg_count <= 0:
            fail("预览里没有 MathJax 生成的 SVG 公式")

        body_text = frame.locator("body").inner_text()
        for needle in ["这段文字从哪来", "三种页面样式的差别"]:
            if needle not in body_text:
                fail("预览缺少正文片段：" + needle)

        # 表格、图片与公式编号都在
        rows = frame.locator("table.tabular tr").count()
        if rows < 4:
            fail("预览里的表格行数不足：%d" % rows)
        img_ok = page.frames[1].eval_on_selector(
            "figure img",
            "el => el.complete && el.naturalWidth > 0",
        )
        if not img_ok:
            fail("figure 里的图片没有加载成功")

        # 切换页面样式后预览仍然可用
        page.select_option("#page-style", "paper")
        frame.locator("p").first.wait_for(timeout=10000)
        if frame.locator("mjx-container svg").count() <= 0:
            fail("切换页面样式后公式没有重新渲染")
        page.select_option("#page-style", "reading")

        # 导出 HTML：拿到下载文件并检查内容
        with page.expect_download() as download_info:
            page.click("#btn-export")
        download = download_info.value
        export_path = os.path.join(os.path.dirname(args.screenshot), "export-check.html")
        download.save_as(export_path)
        with open(export_path, encoding="utf-8") as fp:
            exported = fp.read()
        if "<html" not in exported or "table" not in exported:
            fail("导出的 HTML 内容不完整")
        if len(exported) < 1000:
            fail("导出的 HTML 体积过小：%d" % len(exported))

        # 日志页列出块统计
        page.click('.tab[data-tab="log"]')
        log_text = page.inner_text("#log")
        if "块统计" not in log_text:
            fail("日志页没有块统计")
        page.click('.tab[data-tab="preview"]')

        # 缩放标签随按钮变化
        page.click("#btn-zoom-in")
        if page.inner_text("#zoom-label") != "110%":
            fail("放大后标签不是 110%：" + page.inner_text("#zoom-label"))
        page.click("#btn-zoom-out")

        os.makedirs(os.path.dirname(args.screenshot), exist_ok=True)
        page.screenshot(path=args.screenshot, full_page=False)
        browser.close()

    httpd.shutdown()

    if errors:
        fail("页面有脚本错误：\n  " + "\n  ".join(errors[:5]))

    print("截图：%s" % args.screenshot)
    print("WEB_CHECK_OK")


if __name__ == "__main__":
    main()
