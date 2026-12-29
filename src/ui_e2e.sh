#!/bin/bash
# Accessibility, Compatibility Test: 키보드만으로 설정, 화면 배율 100~200%, 오른쪽 클릭 메뉴, 결과 파일 안내. 화면은 PNG로도 남긴다.
# 사용: ui_e2e.sh [실행 파일 폴더] [wine 실행 스크립트]
V=$1; WINE=$2; HERE=$(cd "$(dirname "$0")" && pwd); C=/tmp/wh/.wine/drive_c; T=$(mktemp -d); export DISPLAY=:9; F=0
z() { echo "Z:$(echo "$1" | tr / '\\')"; }
ok() { if eval "$2"; then echo "PASS $1"; else echo "FAIL $1"; F=$((F+1)); fi; }
kill_wine() { env -i HOME=/tmp/wh PATH=/usr/bin:/bin /usr/lib/wine/wineserver64 -k; sleep 1; }
run() { ($WINE explorer /desktop=shell,1600x1000 "$@" >/dev/null 2>&1 &); }
probe() { rm -f $C/probe.txt; run "$(z $T/probe.exe)"; for i in $(seq 40); do [ -f $C/probe.txt ] && break; sleep .1; done; tr -d '\r' < $C/probe.txt; }
rect() { probe | grep "^[0-9]* $1" | head -1 | awk '{print $(NF-3), $(NF-2), $(NF-1), $NF}'; }
reg() { $WINE reg query 'HKCU\Software\DrawTime' /v $1 2>/dev/null | tr -d '\r' | awk '/REG_/{print $NF}'; }
shot() { import -window root $T/$1.png; }
x86_64-w64-mingw32-gcc -mwindows -o $T/probe.exe "$HERE/probe.c"; kill_wine; $WINE reg delete 'HKCU\Software\DrawTime' /f >/dev/null 2>&1; $WINE reg add 'HKCU\Software\DrawTime' /v guideDone /t REG_DWORD /d 1 /f >/dev/null 2>&1

echo "== 키보드"
run "$(z $V/Drawing_Time.exe)"; sleep 3; xdotool mousemove 1450 300 click 3; sleep .8; shot menu; xdotool key Escape; sleep .5
xdotool mousemove 1549 73 click 1; sleep 1; xdotool mousemove 100 900; shot set; for i in 1 2 3 4 5; do xdotool key Tab; sleep .1; done; shot focus; xdotool key space; sleep .3; ok "Tab과 Space로 그리는 도구를 바꿈" '[ "$(reg input)" = 0x1 ]'
for i in 1 2 3 4 5 6; do xdotool key Tab; done; xdotool key space; sleep .3; ok "Tab과 Space로 멈추기까지를 30초로 바꿈" '[ "$(reg idle)" = 0x1e ]'
xdotool key Tab; xdotool key Return; sleep .4; ok "Tab과 Enter로 작업 표시줄 표시를 끔" '[ "$(reg taskbar)" = 0x0 ]'; xdotool key Return; sleep .3
for i in 1 2 3 4 5 6 7 8; do xdotool key shift+Tab; done; xdotool key space; sleep .3; ok "Shift+Tab으로 되돌아감" '[ "$(reg input)" = 0x0 ]'
xdotool key Right; sleep .3; shot about; xdotool key Right; sleep .3; shot history; ok "화살표로 탭을 넘김" '! cmp -s $T/about.png $T/history.png && ! cmp -s $T/set.png $T/about.png'; xdotool key Right; sleep .3
S=($(rect DrawTimeSettings)); X=${S[0]}; Y=$((S[3]-664-(S[2]-S[0]-440)/2)); shot t0; xdotool mousemove $((X+251)) $((Y+186)); sleep .4; shot tip; xdotool mousemove 100 900; sleep .4; shot t1; ok "i에 마우스를 올리면 설명이 나오고 벗어나면 사라짐" '! cmp -s $T/t0.png $T/tip.png && cmp -s $T/t0.png $T/t1.png'
mkdir -p /tmp/ub; printf '#!/bin/sh\necho "$1" >> /tmp/ub/opened\n' > /tmp/ub/xdg-open; chmod +x /tmp/ub/xdg-open; cp /tmp/ub/xdg-open /tmp/ub/xdg-email; rm -f /tmp/ub/opened
for i in 1 2 3 4; do xdotool key shift+Tab; done; sleep .2; shot focus2; xdotool key Return; sleep 2.5; shot mail; ok "[메일 쓰기]가 개발자 주소로 새 메일을 엶" 'grep -q "^mailto:$(sed -n "s/^#define DEV_MAIL L.\(.*\)./\1/p" "$HERE/dev.h")?subject=Drawing_Time%20v" /tmp/ub/opened'; xdotool key Escape; sleep .3
 rm -f $C/users/$(id -un)/Desktop/Drawing_Time_Report_*
has_set() { [ -n "$(rect DrawTimeSettings)" ]; }; has_set || { xdotool mousemove 1549 73 click 1; sleep 1; }; xdotool mousemove $((X+40)) $((Y+30)) click 1; sleep .3; xdotool key shift+Tab; sleep .2; shot focus3; xdotool key Return; sleep 1.2; shot report; N=$(find $C/users/ -name 'Drawing_Time_Report_*' | head -1); ok "결과 파일이 바탕화면에 생김" '[ -s "$N" ]'; xdotool key Return; sleep 1

echo "== 배율"
for d in 96 120 144 192; do kill_wine; $WINE reg add 'HKCU\Control Panel\Desktop' /v LogPixels /t REG_DWORD /d $d /f >/dev/null 2>&1; for k in x y w h placed max; do $WINE reg delete 'HKCU\Software\DrawTime' /v $k /f >/dev/null 2>&1; done
    run "$(z $V/Drawing_Time.exe)"; sleep 3; A=($(rect "DrawTime ")); s=$((d*100/96)); shot dpi$s; ok "배율 $s%에서 큰 창이 화면 안(${A[*]})" '[ ${#A[@]} = 4 ] && [ ${A[0]} -ge 0 ] && [ ${A[1]} -ge 0 ] && [ ${A[2]} -le 1600 ] && [ ${A[3]} -le 1000 ]'
    k=$(python3 -c "print(min($d/96,(${A[3]}-(${A[1]}))/570))"); xdotool mousemove $(python3 -c "print(int(${A[2]}-(20+24+7)*$k), int(${A[1]}+(20+53)*$k))") click 1; sleep 1; S=($(rect DrawTimeSettings)); shot set$s; ok "배율 $s%에서 설정 창이 화면 안(${S[*]})" '[ ${#S[@]} = 4 ] && [ ${S[1]} -ge 0 ] && [ ${S[3]} -le 1000 ]'
done; kill_wine; $WINE reg delete 'HKCU\Control Panel\Desktop' /v LogPixels /f >/dev/null 2>&1
echo "실패 $F"; echo $T; exit $F
