#!/usr/bin/env bash
# 把仓库内的 MathJax 复制到网页目录，供本地预览与 GitHub Pages 使用。
# 网页目录不重复提交这份 2 MB 文件，来源与校验值见 THIRD_PARTY_NOTICES.md。
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
src="${repo_root}/third_party/mathjax/tex-svg.js"
dest_dir="${repo_root}/web/vendor/mathjax"
dest="${dest_dir}/tex-svg.js"

expected="d4295dc33744836935c1399feece5159577b34c5c8ffb9f1c6324cd82e03a882"

[ -f "${src}" ] || { echo "找不到 ${src}，先运行 python3 scripts/fetch_mathjax.py" >&2; exit 1; }

actual="$(sha256sum "${src}" | awk '{print $1}')"
if [ "${actual}" != "${expected}" ]; then
    echo "MathJax 文件校验不一致：" >&2
    echo "  实际 ${actual}" >&2
    echo "  预期 ${expected}" >&2
    exit 1
fi

mkdir -p "${dest_dir}"
cp "${src}" "${dest}"

# 许可文件一并放到站点里，站内“关于与许可”可以离线打开
cp "${repo_root}/LICENSE" "${repo_root}/web/LICENSE"
cp "${repo_root}/THIRD_PARTY_NOTICES.md" "${repo_root}/web/THIRD_PARTY_NOTICES.md"
rm -rf "${repo_root}/web/LICENSES"
cp -r "${repo_root}/LICENSES" "${repo_root}/web/LICENSES"

echo "已准备：${dest}"
ls -lh "${dest}" | awk '{print "  " $9 "  " $5}'
echo "已复制许可文件：web/LICENSE、web/THIRD_PARTY_NOTICES.md、web/LICENSES/"
