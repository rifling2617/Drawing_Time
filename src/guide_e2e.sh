#!/bin/bash
# E2E Test: 첫 실행 안내를 처음부터 끝까지 마우스로 따라간다(체험판). 실제용은 태블릿이 없는 상태의 흐름을 본다.
# 사용: guide_e2e.sh [실행 파일 폴더] [mspaint.exe] [wine 실행 스크립트]
V=$1; PAINT=$2; WINE=$3; HERE=$(cd "$(dirname "$0")" && pwd); C=/tmp/wh/.wine/drive_c; T=$(mktemp -d); export DISPLAY=:9; F=0
z() { echo "Z:$(echo "$1" | tr / '\\')"; }
ok() { if eval "$2"; then echo "PASS $1"; else echo "FAIL $1"; F=$((F+1)); fi; }
kill_wine() { env -i HOME=/tmp/wh PATH=/usr/bin:/bin /usr/lib/wine/wineserver64 -k; sleep 1; }
run() { ($WINE explorer /desktop=shell,1600x1000 "$@" >/dev/null 2>&1 &); }
probe() { rm -f $C/probe.txt; run "$(z $T/probe.exe)"; for i in $(seq 40); do [ -f $C/probe.txt ] && break; sleep .1; done; tr -d '\r' < $C/probe.txt; }
reg() { $WINE reg query "HKCU\\Software\\$1" /v $2 2>/dev/null | tr -d '\r' | awk '/REG_/{print $NF}'; }
where() { set -- $(probe | grep DrawTimeGuide | head -1 | awk '{print $(NF-3), $(NF-2), $(NF-1), $NF}'); [ -n "$1" ] || return 1; X=$(($1+($3-$1-480)/2)); Y=$(($4-640-($3-$1-480)/2)); }
at() { xdotool mousemove $((X+$1)) $((Y+$2)); }
click() { at $1 $2; xdotool click 1; sleep .4; }
shot() { import -window root -crop 480x640+$X+$Y +repage $T/$1.png; }
blue() { [ "$(convert $T/$1.png -crop 1x1+$2+$3 -format '%[hex:u]' info: | cut -c1-6)" = "$4" ]; }       # 버튼 색으로 [다음]인지 확인
NEXT="300 580"; x86_64-w64-mingw32-gcc -o $T/probe.exe "$HERE/probe.c"; kill_wine
for k in DrawTimeDemo DrawTime; do $WINE reg delete "HKCU\\Software\\$k" /f >/dev/null 2>&1; done; $WINE reg delete 'HKCU\Software\Microsoft\Windows\CurrentVersion\Run' /v DrawTime /f >/dev/null 2>&1; for k in DrawTimeDemo DrawTime; do $WINE reg add "HKCU\\Software\\$k" /v theme /t REG_DWORD /d 5 /f >/dev/null 2>&1; done

echo "== 체험판에서 끝까지"
run "$(z $V/Drawing_Time_Demo.exe)"; sleep 4; ok "처음 켜면 안내가 뜸" where; shot 0
click $NEXT; shot 1; click $NEXT; sleep .3; shot 2; ok "펜 단계는 긋기 전에 [다음]이 없음" '! blue 2 150 560 1B64DA'
click 300 580; shot 2h; ok "[잘 안 돼요]가 도움말을 엶" 'blue 2h 60 580 1B64DA'; click 130 580
at 100 300; xdotool mousedown 1; for i in $(seq 75); do at $((100+(i*9)%280)) $((270+(i*7)%110)); sleep .05; done; shot 2d; xdotool mouseup 1; sleep 1.6; shot 2e; ok "3초 긋고 떼면 [다음]이 나옴" 'blue 2e 150 560 1B64DA'
click $NEXT; sleep 1; where; run "$(z $PAINT)"; sleep 4; P=$(probe); ok "그림 프로그램 단계에서 안내가 맨 위에 남음" 'grep -q "DrawTimeGuide top" <<<"$P"'; shot 3
xdotool mousemove 150 300 click 1; sleep .6; xdotool mousedown 1; for i in $(seq 75); do xdotool mousemove $((150+(i*9)%300)) $((250+(i*7)%200)); sleep .05; done; xdotool mouseup 1; sleep .6; shot 3e; ok "그림 프로그램에서 3초 그으면 [다음]이 나옴" 'blue 3e 150 560 1B64DA'
import -window root $T/full.png; click $NEXT; sleep .4; where; shot 4; click 420 315; ok "작은 시간 끄고 켜기" '[ "$(reg DrawTimeDemo mini)" = 0x5 ]'; click 420 315
click $NEXT; shot 5; click $NEXT; sleep .5; ok "끝내면 안내가 닫히고 다시 뜨지 않게 저장" '! where && [ "$(reg DrawTimeDemo guideDone)" = 0x1 ]'
kill_wine; run "$(z $V/Drawing_Time_Demo.exe)"; sleep 4; ok "다음에 켜면 안내 없이 시작" '! where && probe | grep -q " DrawTimeDemo"'

echo "== 실제용, 태블릿 없음"
kill_wine; run "$(z $V/Drawing_Time.exe)"; sleep 4; where; click $NEXT; at 20 500; sleep .3; shot r0; ok "도구 고르기 단계가 나옴" 'blue r0 150 560 1B64DA'; click $NEXT; shot r1; ok "태블릿이 없으면 [다음]이 없음" '! blue r1 150 560 1B64DA'
click $NEXT; click 340 580; sleep .3; shot r2; at 100 300; xdotool mousedown 1; for i in $(seq 60); do at $((100+(i*9)%280)) $((270+(i*7)%110)); sleep .05; done; xdotool mouseup 1; sleep 1.3; shot r3; ok "막혀도 넘어갈 수 있고, 마우스로는 통과되지 않음" '! blue r3 150 560 1B64DA && [ "$(reg DrawTime gTablet)" = 0x2 ]'
ok "켜고 안내를 보는 동안 자동 실행을 등록하지 않음" '! $WINE reg query "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v DrawTime >/dev/null 2>&1'
click 400 36; ok "[나중에 하기]는 안내만 닫음" '! where && probe | grep -q " DrawTime "'; kill_wine; run "$(z $V/Drawing_Time.exe)"; sleep 4; ok "나중에 하기 뒤에는 다음에 다시 뜸" where
click 60 30; kill_wine; run "$(z $V/Drawing_Time.exe)"; sleep 4; where; click $NEXT; click 240 280; ok "마우스를 고르면 저장됨" '[ "$(reg DrawTime input)" = 0x1 ]'; click $NEXT; sleep .3
at 100 300; xdotool mousedown 1; for i in $(seq 75); do at $((100+(i*9)%280)) $((270+(i*7)%110)); sleep .05; done; xdotool mouseup 1; sleep 1.6; shot rm; ok "마우스를 고르면 태블릿 없이 긋기 단계를 통과" 'blue rm 150 560 1B64DA'
kill_wine; Z=$C/users/$(ls $C/users | grep -v Public | head -1)/Temp/Temp1_test; W=$(WINEDEBUG=-all $WINE cmd /c 'echo %TEMP%' 2>/dev/null | tr -d '\r' | tail -1); Z=$C/$(echo "${W#C:\\}" | tr '\\' /)/Temp1_test; mkdir -p "$Z"; cp $V/Drawing_Time.exe "$Z/"
run "$W\\Temp1_test\\Drawing_Time.exe"; sleep 4; where; shot u; click $NEXT; sleep 1; ok "압축을 안 풀고 열면 안내하고 [앱 닫기]로 끝남" '! probe | grep -q " DrawTime"'
rm -r "$Z"; kill_wine; echo "실패 $F"; echo $T; exit $F
