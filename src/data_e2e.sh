#!/bin/bash
# Migration, Offline, Fault Injection, Load Test: 이전 버전의 기록과 설정, 인터넷 없음, 강제 종료와 저장 실패, 100년치 기록.
# 사용: data_e2e.sh [실행 파일 폴더] [이전 버전 폴더] [mspaint.exe] [wine 실행 스크립트]. 네트워크를 끊는 데 root의 unshare를 쓴다
V=$1; OLD=$2; PAINT=$3; WINE=$4; HERE=$(cd "$(dirname "$0")" && pwd); C=/tmp/wh/.wine/drive_c; T=$(mktemp -d); export DISPLAY=:9; F=0; NET=
R=$C/users/$(id -un)/AppData/Local/DrawTime/record.txt; mkdir -p "$(dirname "$R")"
z() { echo "Z:$(echo "$1" | tr / '\\')"; }
ok() { if eval "$2"; then echo "PASS $1"; else echo "FAIL $1"; F=$((F+1)); fi; }
kill_wine() { env -i HOME=/tmp/wh PATH=/usr/bin:/bin /usr/lib/wine/wineserver64 -k; sleep 1; }
run() { ($NET $WINE explorer /desktop=shell,1600x1000 "$@" >/dev/null 2>&1 &); }
set_() { $WINE reg add 'HKCU\Software\DrawTime' /v $1 /t REG_DWORD /d $2 /f >/dev/null 2>&1; }
dump() { $WINE reg query 'HKCU\Software\DrawTime' 2>/dev/null | tr -d '\r' | grep REG_ | grep -v updateTold | sort; }
probe() { rm -f $C/probe.txt; run "$(z $T/probe.exe)"; for i in $(seq 40); do [ -f $C/probe.txt ] && break; sleep .1; done; tr -d '\r' < $C/probe.txt; }
rect() { for i in 1 2 3 4 5 6; do P=$(probe | grep "^[0-9]* $1" | head -1 | awk '{print $(NF-3), $(NF-2), $(NF-1), $NF}'); [ -n "$P" ] && break; xdotool mousemove 300 600 click 1; sleep 1.5; done; echo "$P"; }
start() { run "$(z $1/Drawing_Time.exe)"; sleep ${2:-2}; run "$(z $PAINT)"; sleep ${3:-4}; }
draw() { xdotool mousemove 200 300 mousedown 1; for i in $(seq $1); do xdotool mousemove $((200+i*7%400)) $((300+i%150)); sleep .03; done; [ -n "$2" ] || xdotool mouseup 1; }
pid() { ps -eo pid,args | awk '$2 ~ /^Z:/ && /Drawing_Time/ {print $1; exit}'; }
today() { awk -v d=$(date +%F) '$1==d{print $2}' "$R"; }
x86_64-w64-mingw32-gcc -mwindows -o $T/probe.exe "$HERE/probe.c"; kill_wine
$WINE reg delete 'HKCU\Software\DrawTime' /f >/dev/null 2>&1; for k in guideDone input month; do set_ $k 1; done

if [[ ${5:-all} =~ all|move ]]; then echo "== Migration"
printf '2024-02-29 3600\n2025-12-31 7261\n2026-01-01 59\n2026-12-01 90000\n' > "$R"; cp "$R" $T/r0; $WINE reg add 'HKCU\Software\DrawTime' /v apps /d 'my paint.exe|b.exe' /f >/dev/null 2>&1
for p in 0 1 2 3 4; do kill_wine; set_ mini $p; start $OLD; A=$(rect DrawTimeMini); kill_wine; dump > $T/s0; start $V; B=$(rect DrawTimeMini); kill_wine; dump > $T/s1
    ok "이전 버전의 작은 시간 위치 $p 그대로($A)" '[ -n "$A" ] && [ "$A" = "$B" ]'; ok "설정값 그대로(위치 $p)" 'cmp -s $T/s0 $T/s1'; done
set_ miniX 437; set_ miniY 611; set_ miniCustom 1; start $V; A=$(rect DrawTimeMini); ok "직접 옮긴 위치 그대로" '[[ $A == "437 611 "* ]]'; kill_wine
set_ miniX 9000; set_ miniY 9000; start $V; A=($(rect DrawTimeMini)); ok "빠진 모니터에 있던 위치는 화면 안으로(${A[*]})" '[ ${#A[@]} = 4 ] && [ ${A[2]} -le 1600 ] && [ ${A[3]} -le 1000 ]'
draw 60; sleep 11; ok "예전 날짜의 기록은 한 줄도 바뀌지 않고 오늘 것만 더해짐" 'head -4 "$R" | cmp -s - $T/r0 && [ "$(today)" -ge 1 ] && [ $(wc -l < "$R") = 5 ]'; kill_wine
start $OLD; ok "이전 버전으로 되돌려도 같은 기록을 읽고 켜짐" '[ -n "$(pid)" ] && head -4 "$R" | cmp -s - $T/r0'; kill_wine; set_ miniCustom 0; set_ mini 0; fi

if [[ ${5:-all} =~ all|fault ]]; then echo "== Offline"
NET="unshare -n"; kill_wine; rm -f "$R"; start $V; draw 80; sleep 11; A=$(today); ok "인터넷이 전혀 없어도 켜지고 시간을 재고 저장함(${A}초)" '[ "${A:-0}" -ge 2 ]'
kill_wine; start $V; draw 80; sleep 11; ok "다시 켜서 그리면 이어서 더해짐" '[ "$(today)" -gt "$A" ]'; NET=; kill_wine
echo "== Fault Injection"
start $V; draw 420 hold; B=$(today); draw 200 hold; P=$(pid); kill -9 $P; xdotool mouseup 1; sleep .5; ok "그리는 중에 강제로 끝나도 기록이 온전하고 10초 안쪽만 잃음" '[ "$(today)" -gt "$A" ] && grep -qxE "[0-9-]+ [0-9]+" "$R" && [ $(wc -l < "$R") = 1 ]'
kill_wine; printf '2026-12-2' > "$R.tmp"; start $V; draw 40; sleep 11; ok "쓰다 만 임시 파일이 남아 있어도 정상" '[ ! -e "$R.tmp" ] && [ "$(today)" -gt "$B" ]'
kill_wine; cp "$R" $T/r1; D=$(dirname "$R"); if mount -t tmpfs -o size=12k tmpfs "$D" 2>/dev/null; then cp $T/r1 "$R"; cp $T/r1 "$D/record_backup.txt"; start $V;      # 12k: 기록, 예비본, 임시 파일이 한 칸(4k)씩
    dd if=/dev/zero of="$D/fill" bs=1k count=99 2>/dev/null; draw 60; sleep 11; ok "디스크가 가득 차도 기존 기록이 남고 앱이 계속 돎" 'cmp -s "$R" $T/r1 && cmp -s "$D/record_backup.txt" $T/r1 && [ -n "$(pid)" ]'
    rm "$D/fill"; sleep 11; ok "자리가 생기면 밀린 시간까지 저장" '[ "$(today)" -gt "$(awk "{print \$2}" $T/r1)" ]'; kill_wine; umount "$D"; else echo "SKIP 디스크 가득 참(mount 불가)"; fi; fi

if [[ ${5:-all} =~ all|load ]]; then echo "== Load"
up() { kill_wine; run "$(z $T/probe.exe)"; sleep 2; local a=$(date +%s%N); run "$(z $V/Drawing_Time.exe)"; until xdotool search --class . getwindowname %@ 2>/dev/null | grep -qx Drawing_Time; do sleep .02; [ $(( ($(date +%s%N)-a)/1000000 )) -gt 20000 ] && break; done; echo $(( ($(date +%s%N)-a)/1000000 )); }
gen() { python3 -c "
import datetime,sys
t=datetime.date.today(); a=max(datetime.date(2000,1,1), t-datetime.timedelta($1))      # 앱은 2000년 이후만 읽는다. 100년치는 앞날의 날짜로 채운다
for i in range($1):
    d=a+datetime.timedelta(i)
    if d!=t: print(d, 20000+i%9000)" > "$R"; }
for y in 1 10 100; do gen $((y*365)); cp "$R" $T/l; m=$(up); sleep 5; P=$(pid); M=$(awk '/^Pss:/{print $2}' /proc/$P/smaps_rollup); run "$(z $PAINT)"; sleep 4; a=$(awk '{print $14+$15}' /proc/$P/stat); sleep 5; c=$(awk '{print $14+$15}' /proc/$P/stat); draw 60; sleep 11
    echo "INFO ${y}년치 $(stat -c %s "$T/l")바이트: 켜기 ${m}ms, 메모리 $((M/1024))MB, 쉬는 중 CPU $(echo "scale=1;($c-$a)/5" | bc)%"; ok "${y}년치 기록을 읽고 저장해도 한 줄도 잃지 않음" 'grep -v "^$(date +%F)" "$R" | cmp -s - $T/l && [ "$(today)" -ge 1 ]'; done; fi
kill_wine; echo "실패 $F"; echo $T; exit $F
