#!/bin/bash
# 버전끼리 CPU와 메모리를 비교한다. 사용: bench.sh [실행 파일 폴더] [mspaint.exe] [wine 실행 스크립트] [idle|front|draw|max|demo ...]
# Wine과 가상 화면에서 잰 값이라 실제 Windows 값이 아니다. 다른 일을 돌리지 않을 때 같은 조건으로 번갈아 잴 것
V=$1; PAINT=$2; WINE=$3; shift 3; export DISPLAY=:9
z() { echo "Z:$(echo "$1" | tr / '\\')"; }
kill_wine() { env -i HOME=/tmp/wh PATH=/usr/bin:/bin /usr/lib/wine/wineserver64 -k; sleep 1; }
run() { ($WINE explorer /desktop=shell,1600x1000 "$@" >/dev/null 2>&1 &); }
pid() { ps -eo pid,args | awk '$2 ~ /^Z:/ && /Drawing_Time/ {print $1; exit}'; }
ns() { cat /proc/$1/task/*/schedstat | awk '{s+=$1} END{printf "%.0f", s/1000}'; }
wake() { cat /proc/$1/task/*/status | awk '/^voluntary/{s+=$2} END{print s}'; }
reg() { $WINE reg add "HKCU\\Software\\$1" /v $2 /t REG_DWORD /d $3 /f >/dev/null 2>&1; }
draw() { local a=() i; for i in $(seq 1200); do a+=(mousemove $((200+i*3%400)) $((300+i%200)) sleep 0.005); done; xdotool mousemove 200 300 mousedown 1 "${a[@]}" "${a[@]}" mouseup 1; }
for M in "$@"; do
    kill_wine; for k in DrawTime DrawTimeDemo; do $WINE reg delete "HKCU\\Software\\$k" /f >/dev/null 2>&1; reg $k guideDone 1; reg $k input 1; done; [ $M = max ] && reg DrawTime max 1 && reg DrawTime placed 1
    E=Drawing_Time; [ $M = demo ] && E=Drawing_Time_Demo; run "$(z $V/$E.exe)"; sleep 2; [ $M = idle ] || run "$(z $PAINT)"; sleep 7
    P=$(pid); xdotool mousemove 300 600; D=; case $M in draw|max|demo) draw & D=$!; sleep 1;; *) sleep 1;; esac
    a=$(ns $P); w=$(wake $P); t=$(date +%s%N); sleep 10; b=$(ns $P); x=$(wake $P); u=$(date +%s%N)
    awk -v m=$M -v c=$((b-a)) -v w=$((x-w)) -v t=$((u-t)) -v r=$(awk '/^Pss:/{print $2}' /proc/$P/smaps_rollup) 'BEGIN{printf "%s CPU %.2f%% 깨어남 %.0f회/초 메모리 %.1fMB\n", m, c*1e5/t, w*1e9/t, r/1024}'
    [ -n "$D" ] && { pkill -P $D xdotool; kill $D 2>/dev/null; xdotool mouseup 1; }
done; kill_wine
