#!/usr/bin/env bash
# 打包 Linux 发布版、调试版和调试符号。
# 用法：package-linux.sh <release-build-dir> <debug-build-dir> <out-dir> <name>
# 环境变量：TAG（可选，写进 BUILD_INFO.txt）、GIT_SHA（可选）、ARCH（默认 x86_64）
set -euo pipefail

if [ "$#" -ne 4 ]; then
    echo "用法：$0 <release-build-dir> <debug-build-dir> <out-dir> <name>" >&2
    exit 2
fi

release_dir="$1"
debug_dir="$2"
out_dir="$3"
name="$4"
arch="${ARCH:-x86_64}"

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
stage_root="${out_dir}/.stage-linux"
binaries=(latex2html-widgets latex2html-quick)

for f in "${binaries[@]}"; do
    [ -x "${release_dir}/${f}" ] || { echo "缺少发布版可执行文件：${release_dir}/${f}" >&2; exit 1; }
    [ -x "${debug_dir}/${f}" ] || { echo "缺少调试版可执行文件：${debug_dir}/${f}" >&2; exit 1; }
done

command -v objcopy >/dev/null || { echo "缺少 objcopy（binutils）" >&2; exit 1; }
command -v strip >/dev/null || { echo "缺少 strip（binutils）" >&2; exit 1; }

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
        echo "架构：linux-${arch}"
        echo "构建类型：见文件名后缀"
        if [ -n "${TAG:-}" ]; then echo "标签：${TAG}"; fi
        if [ -n "${GIT_SHA:-}" ]; then echo "提交：${GIT_SHA}"; fi
        echo "构建时间（UTC）：$(date -u +%Y-%m-%dT%H:%M:%SZ)"
        echo "源码：https://github.com/Cream-CN/latex2html"
        echo
        echo "本包按 GPL-3.0-only 分发，完整源码见上述地址对应标签。"
        echo "运行时需要 Qt 6.2+（含 Qt WebEngine）与 pandoc；公式 SVG 由包内 MathJax 生成。"
    } > "${target}/BUILD_INFO.txt"
}

# 发布版
for f in "${binaries[@]}"; do
    cp "${release_dir}/${f}" "${release_stage}/${f}"
done
copy_docs "${release_stage}"
tar -C "${release_stage}" -czf "${out_dir}/${name}-release.tar.gz" .

# 调试版：保留未 strip 的副本用于提取符号，再对发布用副本做拆分
for f in "${binaries[@]}"; do
    cp "${debug_dir}/${f}" "${symbol_stage}/${f}.full"
    objcopy --only-keep-debug "${symbol_stage}/${f}.full" "${symbol_stage}/${f}.debug"
    rm -f "${symbol_stage}/${f}.full"
    cp "${debug_dir}/${f}" "${debug_stage}/${f}"
    strip --strip-debug --strip-unneeded "${debug_stage}/${f}" || strip --strip-debug "${debug_stage}/${f}"
    objcopy --add-gnu-debuglink="${symbol_stage}/${f}.debug" "${debug_stage}/${f}"
done
copy_docs "${debug_stage}"
tar -C "${debug_stage}" -czf "${out_dir}/${name}-debug.tar.gz" .
tar -C "${symbol_stage}" -czf "${out_dir}/${name}-symbols.tar.gz" .

rm -rf "${stage_root}"

cd "${out_dir}"
sha256sum "${name}-release.tar.gz" "${name}-debug.tar.gz" "${name}-symbols.tar.gz" >> SHA256SUMS
echo "已生成："
ls -lh "${name}"-*.tar.gz | awk '{print "  " $9 "  " $5}'