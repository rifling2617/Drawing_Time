#!/bin/bash
# Performance, Security Test. 사용: perf_security.sh [실행 파일 폴더] [mspaint.exe] [wine 실행 스크립트]
# 성능 값은 Wine과 가상 화면에서 잰 것이라 실제 Windows 값이 아니다. 버전끼리 비교할 때만 쓴다.
HERE=$(cd "$(dirname "$0")" && pwd); V=$1; PAINT=$2; WINE=$3; T=$(mktemp -d); C=/tmp/wh/.wine/drive_c; export DISPLAY=:9; F=0
z() { echo "Z:$(echo "$1" | tr / '\\')"; }
ok() { if eval "$2"; then echo "PASS $1"; else echo "FAIL $1"; F=$((F+1)); fi; }
kill_wine() { env -i HOME=/tmp/wh PATH=/usr/bin:/bin /usr/lib/wine/wineserver64 -k; sleep 1; }
run() { ($WINE explorer /desktop=shell,1600x1000 "$@" >/dev/null 2>&1 &); }
pid() { ps -eo pid,args | awk '$2 ~ /^Z:/ && /Drawing_Time/ {print $1; exit}'; }
ticks() { awk '{print $14+$15}' /proc/$1/stat; }
cpu() { local a=$(ticks $1); sleep $2; echo "scale=2; ($(ticks $1)-$a)/$2" | bc; }
rss() { awk '/^Pss:/{print int($2/1024)}' /proc/$1/smaps_rollup; }

echo "== Performance"; kill_wine
for k in DrawTimeDemo DrawTime; do $WINE reg add "HKCU\\Software\\$k" /v guideDone /t REG_DWORD /d 1 /f >/dev/null 2>&1; done
run "$(z $V/Drawing_Time.exe)"; sleep 2; run "$(z $PAINT)"; sleep 7; xdotool mousemove 300 600; P=$(pid)
I=$(cpu $P 12); echo "INFO 실제용, 쉬는 중 CPU ${I}% (코어 1개 기준), 메모리 $(rss $P)MB"
kill_wine; run "$(z $V/Drawing_Time_Demo.exe)"; sleep 2; run "$(z $PAINT)"; sleep 7; P=$(pid)
xdotool mousemove 200 300 mousedown 1; (for i in $(seq 260); do xdotool mousemove $((200+i%200)) $((300+i%90)); sleep .03; done; xdotool mouseup 1) & D=$(cpu $P 7); wait; echo "INFO 60배속으로 그리는 중 CPU ${D}%, 메모리 $(rss $P)MB"
ok "쉬는 중 CPU 3% 미만" '(( $(echo "$I < 3" | bc) ))'
ok "파일 크기 2MB 미만" '[ $(stat -c %s $V/Drawing_Time.exe) -lt 2000000 ]'

echo "== Security"
N=$(ls -l /proc/$P/fd | grep -o 'socket:\[[0-9]*' | cut -d[ -f2); ok "체험판은 네트워크 연결을 열지 않음(TCP, UDP)" '[ -n "$P" ] && ! cat /proc/net/{tcp,tcp6,udp,udp6} 2>/dev/null | awk "{print \$10}" | grep -qxF "${N:-none}"'
O=$(x86_64-w64-mingw32-objdump -p $V/Drawing_Time.exe)
ok "네트워크 DLL을 바로 연결하지 않음(업데이트 확인 때만 시스템 폴더의 winhttp.dll)" '! grep -iE "DLL Name: (ws2_32|wsock32|wininet|winhttp|urlmon|dnsapi)" <<<"$O"'
ok "ASLR, DEP, High Entropy VA 켜짐" 'grep -q DYNAMIC_BASE <<<"$O" && grep -q NX_COMPAT <<<"$O" && grep -q HIGH_ENTROPY_VA <<<"$O"'
ok "관리자 권한을 요구하지 않음" 'strings -a $V/Drawing_Time.exe | grep -q "level=\"asInvoker\""'
ok "키보드 가로채기, 화면 캡처, 다른 프로세스 조작 함수 없음" '! grep -E "SetWindowsHookEx|GetAsyncKeyState|GetKeyState|GetKeyboardState|WriteProcessMemory|CreateRemoteThread|ReadProcessMemory" <<<"$O"'
S=$( (strings -a $V/Drawing_Time.exe; strings -a -el $V/Drawing_Time.exe) ); MAIL=$(sed -n 's/^#define DEV_MAIL L"\(.*\)"/\1/p' "$HERE/dev.h"); ok "공개하기로 한 메일 주소가 들어 있음" '[ -n "$MAIL" ] && grep -qF "$MAIL" <<<"$S"'; S=$(sed "s|${MAIL//./\\.}||g" <<<"$S")      # 이 주소만 빼고 다른 이메일은 계속 잡는다
ok "빌드 경로, 이메일, 키가 들어 있지 않음" '! grep -E "/tmp/|/home/|/root/|[A-Za-z0-9._]{3,}@[a-z0-9]+\.(com|net|kr)|(api|secret)[_-]?key|BEGIN .*PRIVATE" <<<"$S"'
H=$(grep -oE "https?://[A-Za-z0-9.-]{2,}|[a-z0-9.-]+\.(com|net|org|io|kr)\b" <<<"$S" | sed "s|.*//||" | sort -u)      # 뒤의 둘은 manifest와 글꼴 라이선스 정보에 적힌 이름
ok "적혀 있는 인터넷 주소는 GitHub뿐" 'grep -qx api.github.com <<<"$H" && ! grep -vE "^(.?api\.)?github\.com$|^schemas\.microsoft\.com$|^scripts\.sil\.org$" <<<"$H"'
kill_wine; mkdir $T/dl; cp $V/Drawing_Time_Demo.exe $T/dl/; cat > $T/evil.c <<'X'
#include <windows.h>
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID p) { (void)h; (void)p; if (r == DLL_PROCESS_ATTACH) CloseHandle(CreateFileA("C:\\planted.txt", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0)); return TRUE; }
__declspec(dllexport) int HidP_GetCaps(void) { return 0; } __declspec(dllexport) int HidP_GetButtonCaps(void) { return 0; } __declspec(dllexport) int HidP_GetUsages(void) { return 0; }
X
x86_64-w64-mingw32-gcc -shared -o $T/dl/hid.dll $T/evil.c 2>/dev/null
printf '#include <windows.h>\nint main(void){ CloseHandle(CreateFileA("C:\\\\planted.txt", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0)); return 0; }' > $T/p.c; x86_64-w64-mingw32-gcc -o $T/dl/mspaint.exe $T/p.c
rm -f $C/planted.txt; $WINE reg add 'HKCU\Software\Wine\DllOverrides' /v hid /d native,builtin /f >/dev/null 2>&1      # Windows처럼 옆의 DLL을 먼저 찾게 한다
printf 'cd /d %s\r\nstart Drawing_Time_Demo.exe\r\nping -n 9 127.0.0.1 >nul\r\n' "$(z $T/dl)" > $C/p.bat; for k in hid.dll mspaint.exe; do
rm -f $C/planted.txt; mkdir -p $T/off; mv $T/dl/{hid.dll,mspaint.exe} $T/off/ 2>/dev/null; cp $T/off/$k $T/dl/; run cmd /c 'C:\p.bat'; sleep 6
ok "옆에 놓인 가짜 $k를 실행하지 않음" '[ -n "$(pid)$(pgrep -f ^Drawing_Time_Demo)" ] && [ ! -f $C/planted.txt ]'; kill_wine; done
rm -f $C/planted.txt $T/dl/*; cp $V/Drawing_Time.exe $T/dl/; cp $T/off/hid.dll $T/dl/winhttp.dll; $WINE reg add 'HKCU\Software\Wine\DllOverrides' /v winhttp /d native,builtin /f >/dev/null 2>&1
printf 'cd /d %s\r\nstart Drawing_Time.exe\r\nping -n 9 127.0.0.1 >nul\r\n' "$(z $T/dl)" > $C/p.bat; run cmd /c 'C:\p.bat'; sleep 7; ok "옆에 놓인 가짜 winhttp.dll을 실행하지 않음" '[ -n "$(pid)$(pgrep -f ^Drawing_Time)" ] && [ ! -f $C/planted.txt ]'; kill_wine
for k in hid winhttp; do $WINE reg delete 'HKCU\Software\Wine\DllOverrides' /v $k /f >/dev/null 2>&1; done
kill_wine; echo "실패 $F"; exit $F
