#!/bin/bash
set -euo pipefail
project_dir="$(cd "$(dirname "$0")" && pwd)"
cd "$project_dir"
for capture_python in "$project_dir"/.build-environment/tools/python_env/idf5.5_py*_env/bin/python; do
    if [ -x "$capture_python" ]; then
        "$capture_python" tools/capture_screen.py --interactive
        exit
    fi
done
printf '请先运行 build.command 安装项目工具环境。\n'
read -r -p '按回车关闭。'
