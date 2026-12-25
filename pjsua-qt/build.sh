#!/bin/bash
# 构建 PJSIP-Qt 语音客户端（macOS arm64）
set -e
cd "$(dirname "$0")"

QT_PREFIX="/opt/homebrew/opt/qtbase"
if [ ! -d "$QT_PREFIX/lib/cmake/Qt6" ]; then
    QT_PREFIX="$(brew --prefix qt)"
fi

cmake -S . -B build -DCMAKE_PREFIX_PATH="$QT_PREFIX" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(sysctl -n hw.ncpu)"

echo
echo "构建完成: $(pwd)/build/pjsuaqt.app"
echo
echo "双实例演示（开两个终端，各起一个窗口）:"
echo "  open build/pjsuaqt.app --args -p 5060 -i sip:me@127.0.0.1"
echo "  open build/pjsuaqt.app --args -p 5061 -i sip:peer@127.0.0.1"
echo "  然后在 5060 窗口里呼叫 sip:peer@127.0.0.1:5061"
