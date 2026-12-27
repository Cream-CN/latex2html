#!/usr/bin/env bash
# 打包 macOS 发布版（含 Qt 依赖）、调试版和 dSYM 调试符号。
# 用法：package-macos.sh <release-build-dir> <debug-build-dir> <out-dir> <name>
# 环境变量：TAG、GIT_SHA、ARCH（默认 universal，仅作文件名标识）
set -euo pipefail

if [ "$#" -ne 4 ]; then
    echo "用法：$0 <release-build-dir> <debug-build-dir> <out-dir> <name>" >&2
    exit 2
fi

release_dir="$1"
debug_dir="$2"
out_dir="$3"
name="$4"
arch="${ARCH:-universal}"

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
apps=(latex2html-widgets latex2html-quick)
stage_root="${out_dir}/.stage-macos"

for app in "${apps[@]}"; do
    [ -d "${release_dir}/${app}.app" ] || { echo "缺少应用包：${release_dir}/${app}.app" >&2; exit 1; }
    [ -d "${debug_dir}/${app}.app" ] || { echo "缺少应用包：${debug_dir}/${app}.app" >&2; exit 1; }
done

deployqt="${QT_ROOT_DIR:-}/bin/macdeployqt"
if [ ! -x "${deployqt}" ]; then
    deployqt="$(command -v macdeployqt || true)"
fi
[ -n "${deployqt}" ] && [ -x "${deployqt}" ] || { echo "找不到 macdeployqt，请设置 QT_ROOT_DIR" >&2; exit 1; }
command -v dsymutil >/dev/null || { echo "缺少 dsymutil" >&2; exit 1; }

release_stage="${stage_root}/release"
debug_stage="${stage_root}/debug"
symbol_stage="${stage_root}/symbols"
rm -rf "${stage_root}"
mkdir -p "${release_stage}" "${debug_stage}" "${symbol_stage}" "${out_dir}"

copy_docs() {
    local target="$1"
    cp "${repo_root}/LICENSE" "${target}/LICENSE"
    cp "${repo_root}/THIRD_PARTY_NOTICES.md" "${target}/THIRD_PARTY_NOTICES.md"
    cp "${repo_root}/README.md" "${target}/README.md"
    cp -r "${repo_root}/LICENSES" "${target}/LICENSES"
    {
        echo "程序：latex2html（QtWidgets 版与 QtQuick 版）"
        echo "名称：${name}"
        echo "架构：macos-${arch}"
        echo "构建类型：见文件名后缀"
        if [ -n "${TAG:-}" ]; then echo "标签：${TAG}"; fi
        if [ -n "${GIT_SHA:-}" ]; then echo "提交：${GIT_SHA}"; fi
        echo "构建时间（UTC）：$(date -u +%Y-%m-%dT%H:%M:%SZ)"
        echo "源码：https://github.com/Cream-CN/latex2html"
        echo
        echo "本包按 GPL-3.0-only 分发，完整源码见上述地址对应标签。"
        echo "发布版与调试版都已用 macdeployqt 打包 Qt 依赖并做临时签名；调试符号见符号包中的 dSYM。"
        echo "运行时需要 pandoc；公式 SVG 由包内 MathJax 生成。"
    } > "${target}/BUILD_INFO.txt"
}

for app in "${apps[@]}"; do
    cp -R "${release_dir}/${app}.app" "${release_stage}/${app}.app"
    "${deployqt}" "${release_stage}/${app}.app" -always-overwrite >/dev/null
    codesign --force --deep --sign - "${release_stage}/${app}.app" >/dev/null 2>&1 || true
done
copy_docs "${release_stage}"
tar -C "${release_stage}" -czf "${out_dir}/${name}-release.tar.gz" .

for app in "${apps[@]}"; do
    cp -R "${debug_dir}/${app}.app" "${debug_stage}/${app}.app"
    "${deployqt}" "${debug_stage}/${app}.app" -always-overwrite >/dev/null
    codesign --force --deep --sign - "${debug_stage}/${app}.app" >/dev/null 2>&1 || true
    dsymutil "${debug_stage}/${app}.app/Contents/MacOS/${app}" -o "${symbol_stage}/${app}.dSYM"
done
copy_docs "${debug_stage}"
tar -C "${debug_stage}" -czf "${out_dir}/${name}-debug.tar.gz" .
tar -C "${symbol_stage}" -czf "${out_dir}/${name}-symbols.tar.gz" .

rm -rf "${stage_root}"

cd "${out_dir}"
shasum -a 256 "${name}-release.tar.gz" "${name}-debug.tar.gz" "${name}-symbols.tar.gz" >> SHA256SUMS
echo "已生成："
ls -lh "${name}"-*.tar.gz | awk '{print "  " $9 "  " $5}'