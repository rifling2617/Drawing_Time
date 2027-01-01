#!/bin/bash
# Smoke, E2E, Regression Test. Wine과 가상 화면(Xvfb)에서 마우스로 앱을 실제로 조작한다.
# 사용: e2e.sh [실행 파일 폴더] [이전 버전 폴더] [그림판 대신 쓸 mspaint.exe] [wine 실행 스크립트]
V=$1; OLD=$2; PAINT=$3; WINE=$4; HERE=$(cd "$(dirname "$0")" && pwd); C=/tmp/wh/.wine/drive_c; TMP=$(mktemp -d); export DISPLAY=:9; F=0
z() { echo "Z:$(echo "$1" | tr / '\\')"; }
ok() { if eval "$2"; then echo "PASS $1"; else echo "FAIL $1"; F=$((F+1)); fi; }
kill_wine() { env -i HOME=/tmp/wh PATH=/usr/bin:/bin /usr/lib/wine/wineserver64 -k; sleep 1; }
run() { ($WINE explorer /desktop=shell,1600x1000 "$@" >/dev/null 2>&1 &); }
probe() { rm -f $C/probe.txt; run "$(z $TMP/probe.exe)"; for i in $(seq 40); do [ -f $C/probe.txt ] && break; sleep .1; done; tr -d "\r" < $C/probe.txt; }
has() { probe | grep -q " $1"; }
pos() { probe | grep -n " $1" | head -1 | cut -d: -f1; }
shot() { import -window root -crop "$2" +repage $TMP/$1.png; }
same() { cmp -s <(convert $TMP/$1.png rgb:-) <(convert $TMP/$2.png rgb:-); }
BIG=180x60+1280+114; GEAR="1549 99"
seen() { for i in 1 2 3 4 5 6 7 8; do P=$(probe); grep -q "^[0-9]* $1" <<<"$P" && return 0; front; done; return 1; }      # probe가 앞 창이 되면 작은 창이 숨을 수 있어 다시 본다
rect() { seen "$1"; set -- $(grep "^[0-9]* $1" <<<"$P" | head -1 | awk '{print $(NF-3), $(NF-2), $(NF-1), $NF}'); L=$1; T=$2; R=$3; B=$4; }      # 창 위치를 L T R B에 넣는다
front() { xdotool mousemove 300 600 click 1; sleep 1.8; }         # probe가 앞 창을 바꾸므로 그림판을 다시 앞으로
# 작은 창의 빨간 숫자가 $1 $2 자리에 화면에 보일 때까지 기다린다(그림 프로그램이 앞이 아니면 숨는 것이 정상이라서)
shown() { for i in 1 2 3 4 5 6 7 8; do n=$(import -window root -crop 100x26+$1+$2 +repage -depth 8 rgb:- | python3 -c "import sys;d=sys.stdin.buffer.read();print(sum(d[i]>180 and d[i+1]<80 and d[i+2]<80 for i in range(0,len(d)-2,3)))"); [ "$n" -gt 40 ] && return 0; front; done; echo "INFO 작은 창이 안 보임 $1 $2"; return 1; }
clickat() { xdotool mousemove $1 $2; sleep .15; xdotool click 1; sleep .4; }
dragto() { xdotool mousemove $1 $2 mousedown 1; for i in $(seq 40); do xdotool mousemove $(($1+($3-$1)*i/40)) $(($2+($4-$2)*i/40)); sleep .06; done; sleep .3; xdotool mousemove $3 $4; sleep .2; xdotool mouseup 1; sleep .5; }      # 빠르게 끌면 Wine이 커서 좌표를 지나치게 알려줄 때가 있어 천천히 끈다
reg() { $WINE reg query "HKCU\\Software\\$1" /v $2 2>/dev/null | tr -d '\r' | awk '/REG_/{print $NF}'; }
draw() { xdotool mousemove 200 300 mousedown 1; for i in $(seq ${1:-10}); do xdotool mousemove $((200+i*10)) $((300+i*5)); sleep .03; done; xdotool mouseup 1; }
up() { ps -eo args | grep -q "^Z:.*$1"; }
x86_64-w64-mingw32-gcc -mwindows -o $TMP/probe.exe "$HERE/probe.c"

echo "== Smoke"; kill_wine; $WINE reg delete 'HKCU\Software\DrawTimeDemo' /f >/dev/null 2>&1
for k in DrawTimeDemo DrawTime; do $WINE reg add "HKCU\\Software\\$k" /v guideDone /t REG_DWORD /d 1 /f >/dev/null 2>&1; $WINE reg add "HKCU\\Software\\$k" /v idle /t REG_DWORD /d 0 /f >/dev/null 2>&1; $WINE reg add "HKCU\\Software\\$k" /v theme /t REG_DWORD /d 5 /f >/dev/null 2>&1; done      # 떼면 바로 멈추는 설정으로 시작한다. 안내는 guide_e2e.sh에서 따로 확인
run "$(z $V/Drawing_Time_Demo.exe)"; sleep 2; run "$(z $PAINT)"; sleep 6
P=$(probe); ok "체험판이 켜지고 큰 창이 보임" 'grep -q " DrawTimeDemo" <<<"$P"'; ok "작업 표시줄용 창" 'grep -q " DrawTimeTask min" <<<"$P"'; ok "작은 시간이 맨 위" 'grep -q " DrawTimeX top" <<<"$P" && grep -q " DrawTimeMini top" <<<"$P"'; front; rect DrawTimeMini; ML=$L; MT=$T; MINI=130x26+$((L+2))+$((T+2)); front; rect DrawTimeX; ml=$ML; mt=$MT; bx=$((L+12-ml)); XB="$((R-12)) $((T+13))"; LB="$((L+12)) $((T+13))"; front

echo "== E2E"
shot a $MINI; draw; sleep .15; shot b $MINI; sleep .8; shot c $MINI
ok "그리면 시간이 오름" '! same a b'; ok "떼면 0.15초 뒤에도 0.95초 뒤에도 같은 시간" 'same b c'
for i in 1 2 3 4 5 6; do draw 12; done; sleep .5; shot t 260x100+670+45; ok "20분 목표 달성 화면" '[ $(convert $TMP/t.png -fill black +opaque "#1B64DA" -format "%[fx:int(mean*w*h)]" info:) -gt 100 ]'
sleep 4; xdotool mousemove $XB click 1; sleep .4; ok "X를 누르면 작은 창만 꺼짐" '! has DrawTimeX && has DrawTimeDemo'; ok "X 상태 저장" '[ "$(reg DrawTimeDemo mini)" = 0x5 ]'
shot d $BIG; draw 30; sleep .4; shot e $BIG; ok "작은 창을 꺼도 시간은 오름" '! same d e'
xdotool mousemove $GEAR click 1; sleep .8; S=$(probe | grep DrawTimeSettings | awk '{print $(NF-3), $(NF-2), $(NF-1), $NF}'); ok "톱니바퀴가 설정 창을 엶" '[ -n "$S" ]'
set -- $S; X=$1; Y=$(($4-664-($3-$1-440)/2)); click() { xdotool mousemove $((X+$1)) $((Y+$2)) click 1; sleep .4; }
click 390 208; ok "작업 표시줄 표시 끄기" '! has DrawTimeTask && [ "$(reg DrawTimeDemo taskbar)" = 0x0 ]'
click 390 208; ok "작업 표시줄 표시 켜기" 'has DrawTimeTask && [ "$(reg DrawTimeDemo taskbar)" = 0x1 ]'
click 390 274; A=$(reg DrawTimeDemo closeQuit); click 390 274; ok "X를 누를 때 완전히 끄기와 백그라운드 유지를 설정에서 바꿈" '[ "$A" = 0x1 ] && [ "$(reg DrawTimeDemo closeQuit)" = 0x0 ]'
click 390 340; ok "작은 시간 다시 켜기" '[ "$(reg DrawTimeDemo mini)" = 0x0 ]'
import -window root $TMP/set0.png; click 100 30; import -window root $TMP/set1.png; click 180 30; import -window root $TMP/set2.png; xdotool click 5 click 5 click 5; sleep .4; import -window root $TMP/set3.png
ok "앱 정보, 개발 기록, 스크롤이 서로 다른 화면" '! same set0 set1 && ! same set1 set2 && ! same set2 set3'
xdotool key Escape; sleep .4; ok "Esc로 설정 창만 닫힘" '! has DrawTimeSettings && has DrawTimeDemo'
sleep 1.5; xdotool mousemove 300 600 click 1; sleep 1; ok "그림판으로 돌아오면 작은 시간이 다시 뜸" 'seen "DrawTimeX top"'
pick() { xdotool mousemove $GEAR click 1; sleep .8; S=$(probe | grep DrawTimeSettings | awk '{print $(NF-3), $(NF-2), $(NF-1), $NF}'); set -- $1 $S; X=$2; Y=$(($5-664-($4-$2-440)/2)); click $1 135; import -window root $TMP/pick$1.png; xdotool key Escape; sleep .4; front; front; shown $ML $MT; }      # 뗀 뒤 타이머가 가는 시간 고르기
pick 170; ok "설정에서 [3초]를 고르면 저장됨" '[ "$(reg DrawTimeDemo idle)" = 0x3 ]'; front; front; shown $ML $MT; draw; sleep .5; shot i1 $MINI; sleep 1; shot i2 $MINI; sleep 2.2; shot i3 $MINI; sleep 1.5; shot i4 $MINI; ok "3초: 떼도 이어서 오르다가 3초 뒤 멈춤" '! same i1 i2 && ! same i2 i3 && same i3 i4'
pick 270; ok "[10초]를 고르면 저장됨" '[ "$(reg DrawTimeDemo idle)" = 0xa ]'; front; front; shown $ML $MT; draw; sleep 5; shot j1 $MINI; sleep 1; shot j2 $MINI; sleep 5; shot j3 $MINI; sleep 1.5; shot j4 $MINI; ok "10초: 6초 뒤에도 오르고 11초 뒤에는 멈춤" '! same j1 j2 && same j3 j4'
draw; sleep .5; shot k0 $BIG; xdotool mousemove $GEAR click 1; sleep .8; shot k1 $BIG; sleep 1.5; shot k2 $BIG; ok "기다리는 중에 다른 창으로 가면 바로 멈춤" '! same k0 k1 && same k1 k2'; xdotool key Escape; sleep .4; front; shot k3 $BIG; sleep 1.5; shot k4 $BIG; ok "돌아와도 다시 긋기 전에는 오르지 않음" 'same k3 k4'
pick 70; ok "[바로]를 고르면 저장됨" '[ "$(reg DrawTimeDemo idle)" = 0x0 ]'

front      # 위치를 먼저 다 재고, 누르는 동안에는 probe를 돌리지 않는다
shown $ml $mt; clickat $((ml+bx)) $((mt+14)); dragto $((ml+50)) $((mt+14)) 450 614; front; rect DrawTimeMini; ok "자물쇠를 풀고 끌면 작은 창이 따라 옴" '[ "$L $T" = "400 600" ]'
front; shown 400 600; clickat $((400+bx)) 614; dragto 450 614 700 614; front; rect DrawTimeMini; ok "다시 고정하면 끌리지 않고 위치가 저장됨" '[ "$L $T" = "400 600" ] && [ "$(reg DrawTimeDemo miniX)" = 0x190 ]'
front; seen DrawTimeX; ok "옮긴 자리에서도 숫자는 클릭이 통과" 'grep -qE "^point (Notepad|Edit) DrawTimeX" <<<"$P"'
big() { rect DrawTimeDemo; W=$((R-L)); H=$((B-T)); }
run "$(z $V/Drawing_Time_Demo.exe)"; sleep 1; big; W0=$W; H0=$H; R0=$R; dragto $((L+21)) $((T+300)) $((L-79)) $((T+300)); big; ok "왼쪽 가장자리를 끌면 넓어지고 오른쪽은 제자리" '[ $W = $((W0+100)) ] && [ $R = $R0 ] && [ $H = $H0 ]'
dragto $((L+22)) $((B-22)) $((L-300)) $((B-290)); big; import -window root $TMP/big1.png; ok "모서리를 끌면 가로로 넓은 두 칸 배치" '[ $W -gt 700 ] && [ $H -lt 420 ]'; W1=$W; H1=$H; L1=$L
Z() { python3 -c "w,h=$W,$H;print(min(2,max(min(w/360,h/670),min(w/680,h/410))))"; }; K=$(Z); btn() { echo "$(python3 -c "print(int($R-(20+12+34*(2-$1)+17)*$K), int($T+41*$K))")"; }
clickat $(btn 1); big; import -window root $TMP/max.png; ok "최대화" '[ $W = 1600 ] && [ $H -ge 900 ] && [ "$(reg DrawTimeDemo max)" = 0x1 ]'
K=$(python3 -c "w,h=$W,$H;print(min(2,max(min(w/320,h/630),min(w/640,h/370))))"); clickat $(python3 -c "print(int($R-(34+17)*$K), int($T+21*$K))"); big; ok "이전 크기로" '[ "$W $H $L" = "$W1 $H1 $L1" ]'
K=$(Z); clickat $(btn 0); ok "최소화하면 큰 창만 사라지고 작업 표시줄에 남음" '! has "DrawTimeDemo " && has DrawTimeTask'; run "$(z $V/Drawing_Time_Demo.exe)"; sleep 1.5; big; ok "다시 부르면 같은 크기로 나옴" '[ "$W $H" = "$W1 $H1" ]'
clickat $(btn 2); sleep .5; xdotool key Return; sleep .6; ok "닫으면 알림 영역에만 남고 계속 실행" '! has "DrawTimeDemo " && ! has DrawTimeTask && up Drawing_Time_Demo.exe'; run "$(z $V/Drawing_Time_Demo.exe)"; sleep 1.5; big; ok "닫은 뒤에도 다시 열림" 'has "DrawTimeDemo " && has DrawTimeTask'
kill_wine; for k in x y w h max placed miniCustom; do $WINE reg delete 'HKCU\Software\DrawTimeDemo' /v $k /f >/dev/null 2>&1; done; run "$(z $V/Drawing_Time_Demo.exe)"; sleep 2; run "$(z $PAINT)"; sleep 6

shot q1 240x70+1300+508; xdotool mousemove 1420 560 click 1; sleep 1; shot q2 240x70+1300+508; xdotool mousemove 1420 560 click 1; sleep 1; shot q3 240x70+1300+508; ok "명언 칸을 누를 때마다 명언이 바뀜" '! same q1 q2 && ! same q2 q3'
echo "== Regression"; front; shown $ML $MT
xdotool mousemove 300 400 mousedown 1 mousemove 330 400; sleep .8; shot f $MINI; sleep .8; shot g $MINI; xdotool mouseup 1; ok "누른 채 가만히 있으면 멈춤" 'same f g'
xdotool mousemove $GEAR click 1; sleep .5; xdotool key Escape; sleep .3; xdotool mousemove 300 600 click 1; sleep 9; ok "메뉴와 설정을 쓴 뒤에도 그림판을 누르면 큰 창이 그 뒤로 감" '[ $(pos DrawTimeDemo) -gt $(pos Notepad) ]'
big() { rect DrawTimeDemo; W=$((R-L)); H=$((B-T)); }
# Wine은 겹치지 않은 창의 순서를 바꾸지 않고, 겹쳐도 화면보다 늦게 적는다(보통 창도 같음). 그림판과 겹치게 옮겨서 화면으로 확인하고 되돌린다
run "$(z $V/Drawing_Time_Demo.exe)"; sleep 2.5; dragto 1400 66 900 66; sleep .5; ok "부르면 그림판보다 앞이고 맨 위 창은 아님" '[ $(pos DrawTimeDemo) -lt $(pos Notepad) ] && ! has "DrawTimeDemo top"'; sleep 9; ok "9초가 지나도 저절로 뒤로 가지 않음" '[ $(pos DrawTimeDemo) -lt $(pos Notepad) ]'; import -window root $TMP/ahead.png; front; import -window root $TMP/behind.png; white() { [ "$(convert $TMP/$1.png -crop 150x300+770+250 +repage -unique-colors -format '%w %[hex:u]' info:)" = "1 FFFFFF" ]; }; ok "그림판을 누르면 큰 창이 뒤로 감(화면에서 확인)" '! white ahead && white behind'; run "$(z $V/Drawing_Time_Demo.exe)"; sleep 2.5; dragto 900 66 1400 66; front
CK=100x22+1460+60; shot c0 $CK; sleep 1.1; shot c1 $CK; sleep 1.1; shot c2 $CK; ok "현재 시각이 1초마다 바뀜" '! same c0 c1 && ! same c1 c2'
sleep 1; xdotool mousemove 300 600 click 1; sleep 1; seen DrawTimeX; ok "작은 시간의 숫자는 클릭이 통과하고 X만 눌림" 'grep -q "DrawTimeX top" <<<"$P" && grep -qE "^point (Notepad|Edit) DrawTimeX" <<<"$P"'
red() { import -window root -crop 100x26+$ML+$MT +repage -depth 8 rgb:- | python3 -c "import sys;d=sys.stdin.buffer.read();print(sum(d[i]>180 and d[i+1]<80 and d[i+2]<80 for i in range(0,len(d)-2,3)))"; }
front; sleep 3.5; A=$(red); for w in $(xdotool search --name Notepad); do xdotool windowraise $w; done; sleep 1.6; B=$(red); import -window root $TMP/cover.png; echo "INFO 빨간 점 $A, $B"; ok "작은 시간이 그림판에 가려져도 다시 맨 위로 올라옴" '[ "$A" -gt 40 ] && [ "$B" -gt 40 ]'
n=$(pgrep -fc 'Drawing_Time_Demo.exe'); run "$(z $V/Drawing_Time_Demo.exe)"; sleep 2; ok "두 번 켜도 하나만 실행" '[ $(probe | grep -c " DrawTimeDemo") = 1 ]'
kill_wine; R1=$C/users/root/AppData/Local/DrawTime/record.txt; mkdir -p "$(dirname "$R1")"; [ -s "$R1" ] || echo "2026-12-01 600" > "$R1"      # 새 시험 환경에서도 이어받을 기록과 자동 실행이 있게 한다
$WINE reg add 'HKCU\Software\Microsoft\Windows\CurrentVersion\Run' /v DrawTime /d old /f >/dev/null 2>&1
run "$(z $OLD/Drawing_Time.exe)"; sleep 2; run "$(z $V/Drawing_Time.exe)"; sleep 2; run "$(z $PAINT)"; sleep 5; B0=$(cat "$R1")
ok "이전 버전을 끝내고 이어받음" 'up "$(basename $V).Drawing_Time.exe" && ! up "$(basename $OLD).Drawing_Time.exe"'
draw; draw; sleep 11; ok "실제용은 마우스를 세지 않고 기록도 그대로" '[ "$(cat "$R1")" = "$B0" ]'
kill_wine; $WINE reg add 'HKCU\Software\DrawTime' /v input /t REG_DWORD /d 1 /f >/dev/null 2>&1; run "$(z $V/Drawing_Time.exe)"; sleep 2; run "$(z $PAINT)"; sleep 5; rect Notepad; dragto $((L+120)) $((T+12)) $((L+200)) $((T+40)); dragto $((L+200)) $((T+40)) $((L+120)) $((T+12)); sleep 11; ok "마우스를 골라도 제목 표시줄을 끄는 것은 세지 않음" '[ "$(cat "$R1")" = "$B0" ]'
for i in 1 2 3 4 5; do draw 12; done; sleep 11; ok "마우스를 고르면 실제용도 캔버스의 끌기를 셈" '[ "$(cat "$R1")" != "$B0" ]'
B1=$(cat "$R1"); $WINE reg add 'HKCU\Software\DrawTime' /v closeQuit /t REG_DWORD /d 1 /f >/dev/null 2>&1; sleep 10; for i in 1 2 3; do draw 12; done; run "$(z $V/Drawing_Time.exe)"; sleep 2; clickat $(xy=($(probe | grep " DrawTime " | head -1 | awk '{print $(NF-3), $(NF-2), $(NF-1), $NF}')); echo $((xy[2]-49)) $((xy[1]+41))); sleep 1.5
ok "완전히 끄기를 고르면 X로 프로그램이 꺼지고, 방금 그린 시간까지 저장됨" '! up "$(basename $V).Drawing_Time.exe" && [ "$(cat "$R1")" != "$B1" ]'
run "$(z $V/Drawing_Time.exe)"; sleep 3; ok "꺼진 뒤 다시 켜짐" 'up "$(basename $V).Drawing_Time.exe"'; for k in input closeQuit; do $WINE reg delete 'HKCU\Software\DrawTime' /v $k /f >/dev/null 2>&1; done
ok "자동 실행 경로가 새 파일을 따옴표로 가리킴" '$WINE reg query "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v DrawTime | grep -qF "\"$(z $V/Drawing_Time.exe)\""'
kill_wine; echo "실패 $F"; echo "$TMP"; exit $F
