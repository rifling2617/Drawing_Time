#!/bin/sh
# Ubuntu: apt-get install g++ mingw-w64
# 사용: build.sh [출력 폴더] [추가 컴파일 옵션]
set -e
cd "$(dirname "$0")"
O=${1:-/tmp/drawtime}; [ $# -gt 0 ] && shift; mkdir -p "$O"
python3 quotes.py
g++ -Wall -Wextra -o "$O/test_core" test_core.cpp && "$O/test_core"
N=$(sed -n 's/^#define APP_VERSION L"v\([0-9]*\)"/\1/p' about.h)      # exe 속성의 버전도 APP_VERSION에서 가져온다
x86_64-w64-mingw32-windres -DAPP_NUM="$N" app.rc "$O/app.o"
x86_64-w64-mingw32-g++ -std=c++17 -Wall -Wextra -O2 -s -static -municode -mwindows "$@" main.cpp "$O/app.o" -o "$O/Drawing_Time.exe" -lgdiplus  -lgdi32 -lshell32 -ladvapi32 -lole32
ls -l "$O/Drawing_Time.exe"
