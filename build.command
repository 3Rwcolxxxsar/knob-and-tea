#!/bin/bash
set -euo pipefail

project_dir="$(cd "$(dirname "$0")" && pwd)"
build_environment="$project_dir/.build-environment"
idf_source="$build_environment/esp-idf"
output_file="$project_dir/tea-ritual-v1.5.0-480x480-0x0.bin"

finish() {
    result=$?
    if [ "$result" -ne 0 ]; then
        printf '\n编译没有完成。请保留终端里的报错信息。\n'
    fi
    if [ -t 0 ]; then
        read -r -p '按回车关闭窗口。' || true
    fi
}
trap finish EXIT

cd "$project_dir"
printf '开始生成茶动画固件。首次运行需要联网下载 ESP-IDF 和工具链。\n'
mkdir -p "$build_environment"

python_command=""
for candidate in /opt/anaconda3/bin/python3 python3.13 python3.12 python3.11 python3; do
    if command -v "$candidate" >/dev/null 2>&1 && "$candidate" -c 'import sys; sys.exit(not ((3, 10) <= sys.version_info[:2] < (3, 14)))' 2>/dev/null; then
        python_command="$candidate"
        break
    fi
done
if [ -z "$python_command" ]; then
    printf '需要 Python 3.10 至 3.13。\n' >&2
    exit 1
fi

python_command="$(command -v "$python_command")"
export PATH="$(dirname "$python_command"):$PATH"
export IDF_TOOLS_PATH="$build_environment/tools"

if [ ! -d "$idf_source/.git" ]; then
    git clone --branch v5.5.5 --depth 1 --recursive --shallow-submodules \
        https://github.com/espressif/esp-idf.git "$idf_source"
fi
git -C "$idf_source" submodule update --init --recursive --depth 1

"$python_command" "$idf_source/tools/idf_tools.py" install --targets esp32s3
"$python_command" "$idf_source/tools/idf_tools.py" install cmake ninja
"$python_command" "$idf_source/tools/idf_tools.py" install-python-env

# The SDK environment script manages its own optional environment variables.
set +u
. "$idf_source/export.sh"
set -u

idf.py -B build-lvgl -DTEA_BENCHMARK=OFF build
idf.py -B build-lvgl merge-bin -o "$output_file" -f raw
printf '\n茶动画固件已生成\n%s\n烧录地址为 0x0。\n' "$output_file"
open -R "$output_file"
