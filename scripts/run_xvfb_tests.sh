#!/usr/bin/env bash
# 构建并运行核心单元测试，再在 Xvfb 下自检 QtWidgets 和 QtQuick 两套界面。
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-${ROOT_DIR}/build}"
BUILD_TYPE="${BUILD_TYPE:-Debug}"
JOBS="${JOBS:-4}"

if ! command -v xvfb-run >/dev/null 2>&1; then
    echo "未找到 xvfb-run，请先安装 xvfb 包。" >&2
    exit 1
fi

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE="${BUILD_TYPE}"
cmake --build "${BUILD_DIR}" --parallel "${JOBS}"

QT_QPA_PLATFORM=offscreen ctest --test-dir "${BUILD_DIR}" --output-on-failure

mkdir -p "${BUILD_DIR}/screenshots"

for app in widgets quick; do
    cfg_dir="$(mktemp -d)"
    log_file="${BUILD_DIR}/screenshots/${app}-selftest.log"
    png_file="${BUILD_DIR}/screenshots/${app}-ui.png"

    echo "=== 运行 ${app} Xvfb 自检 ==="
    set +e
    xvfb-run -a -s "-screen 0 1600x1000x24" env \
        QT_QPA_PLATFORM=xcb \
        QT_QUICK_BACKEND=software \
        LIBGL_ALWAYS_SOFTWARE=1 \
        QTWEBENGINE_CHROMIUM_FLAGS="--no-sandbox --disable-gpu" \
        XDG_CONFIG_HOME="${cfg_dir}" \
        "${BUILD_DIR}/latex2html-${app}" --self-test --screenshot "${png_file}" \
        >"${log_file}" 2>&1
    rc=$?
    set -e
    rm -rf -- "${cfg_dir}"

    tail -n 5 "${log_file}"

    if [ "${rc}" -ne 0 ]; then
        echo "${app} 自检退出码为 ${rc}，完整日志见 ${log_file}" >&2
        exit "${rc}"
    fi
    if ! grep -q "SELF_TEST_OK" "${log_file}"; then
        echo "${app} 自检日志缺少 SELF_TEST_OK，见 ${log_file}" >&2
        exit 1
    fi
    if grep -E "TypeError|ReferenceError|SELF_TEST_FAIL" "${log_file}" >/dev/null; then
        echo "${app} 自检日志含 QML 错误或失败标记，见 ${log_file}" >&2
        grep -E "TypeError|ReferenceError|SELF_TEST_FAIL" "${log_file}" >&2
        exit 1
    fi

    echo "${app} 自检通过，截图：${png_file}"
done
