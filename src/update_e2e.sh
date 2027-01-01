#!/bin/bash
# E2E, Security Test: 업데이트 확인. 가짜 서버(127.0.0.1)로 답을 바꿔 가며 앱이 알리는지, 조용한지 본다.
# 사용: update_e2e.sh [wine 실행 스크립트]. wine 스크립트의 PATH에 /tmp/ub를 넣어 두면 브라우저 대신 여는 주소를 적는다
WINE=$1; HERE=$(cd "$(dirname "$0")" && pwd); T=$(mktemp -d); export DISPLAY=:9; F=0; CUR=$(sed -n 's/^#define APP_VERSION L"v\([0-9]*\)"/\1/p' "$HERE/about.h"); NEW=$((CUR+1)); mkdir -p /tmp/ub; URL=/tmp/ub/opened
z() { echo "Z:$(echo "$1" | tr / '\\')"; }
ok() { if eval "$2"; then echo "PASS $1"; else echo "FAIL $1"; F=$((F+1)); fi; }
kill_wine() { env -i HOME=/tmp/wh PATH=/usr/bin:/bin /usr/lib/wine/wineserver64 -k; sleep 1; }
run() { ($WINE explorer /desktop=shell,1600x1000 "$@" >/dev/null 2>&1 &); }
reg() { $WINE reg query 'HKCU\Software\DrawTime' /v $1 2>/dev/null | tr -d '\r' | awk '/REG_/{print $NF}'; }
unreg() { $WINE reg delete 'HKCU\Software\DrawTime' /v $1 /f >/dev/null 2>&1; }
pill() { import -window root -crop 130x24+1282+30 +repage "$T/p.png"; [ "$(convert "$T/p.png" -fill black +opaque '#D4E2FA' -format '%[fx:int(mean*w*h)]' info:)" -gt 300 ]; }      # 새 버전 단추의 옅은 파란 바탕
printf '#!/bin/sh\necho "$1" >> %s\n' $URL > /tmp/ub/xdg-open; chmod +x /tmp/ub/xdg-open
b() { mkdir -p $T/$1; "$HERE/build.sh" $T/$1 "-DUPDATE_HOST=L\"127.0.0.1\"" -DUPDATE_PORT=$2 -DUPDATE_FLAGS=$3 >$T/$1.log 2>&1 || cat $T/$1.log; }
b plain 8931 0 & b tls 8932 WINHTTP_FLAG_SECURE & wait; cp $T/plain/Drawing_Time.exe $T/plain/Drawing_Time_Demo.exe
cat > $T/s.py <<'P'
import http.server, socket, ssl, struct, sys, time, threading
d = sys.argv[1]
class H(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def do_GET(s):
        open(d + '/req', 'a').write(s.requestline + '\n' + str(s.headers))
        m = open(d + '/mode').read().strip()
        if m == 'hang': time.sleep(25)
        b = b'{"message":"Not Found"}' if m == '404' else b'<html>login v99</html>' if m == 'html' else b'x' * (3 << 20) if m == 'big' else ('{"url":"u","tag_name":"%s","html_url":"https://evil.example/"}' % m).encode()
        if m == 'reset': s.connection.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('ii', 1, 0)); s.close_connection = True; return
        if m == 'cut': s.send_response(200); s.send_header('Content-Length', '5000'); s.end_headers(); s.wfile.write(b'{"tag_name":"v'); s.close_connection = True; return
        if m == '302': s.send_response(302); s.send_header('Location', 'http://127.0.0.1:8931/repos/x'); s.send_header('Content-Length', '0'); s.end_headers(); return
        if m == 'bytes': b = bytes(range(256)) * 40
        if m == 'empty': b = b''
        try: s.send_response(int(m) if m in ('429', '500', '503') else 404 if m == '404' else 403 if m == '403' else 200); s.send_header('Content-Length', str(len(b))); s.end_headers(); s.wfile.write(b)
        except OSError: pass
    def log_message(s, *a): pass
a = http.server.ThreadingHTTPServer(('127.0.0.1', 8931), H); t = http.server.ThreadingHTTPServer(('127.0.0.1', 8932), H)
c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); c.load_cert_chain(d + '/c.pem', d + '/k.pem'); t.socket = c.wrap_socket(t.socket, server_side=True, do_handshake_on_connect=False)
threading.Thread(target=t.serve_forever, daemon=True).start(); a.serve_forever()
P
openssl req -x509 -newkey rsa:2048 -nodes -keyout $T/k.pem -out $T/c.pem -days 2 -subj /CN=127.0.0.1 -addext subjectAltName=IP:127.0.0.1 2>/dev/null
serve() { python3 $T/s.py $T & S=$!; sleep .7; }
go() { kill_wine; echo "$1" > $T/mode; rm -f $T/req $URL; run "$(z $T/${2:-plain}/Drawing_Time${3}.exe)"; sleep ${4:-5}; }
fails() { [ -f $T/req ] && ! pill && [ -z "$(reg updateTold)" ] && [ ! -f $URL ] && pgrep -f 'Drawing_Time.exe' >/dev/null; }

kill_wine; for k in DrawTime DrawTimeDemo; do $WINE reg add "HKCU\\Software\\$k" /v guideDone /t REG_DWORD /d 1 /f >/dev/null 2>&1; $WINE reg add "HKCU\\Software\\$k" /v theme /t REG_DWORD /d 5 /f >/dev/null 2>&1; done; for k in x y w h max placed updateTold; do unreg $k; done
serve
go v$NEW; import -window root $T/new.png; ok "새 버전이면 큰 창에 단추가 나옴" pill; ok "알린 버전을 기억" '[ "$(reg updateTold)" = $(printf 0x%x $NEW) ]'
ok "켜기만 해서는 브라우저를 열지 않음" '[ ! -f $URL ]'; ok "확인은 한 번만" '[ $(grep -c ^GET $T/req) = 1 ]'
ok "보내는 것은 앱 이름과 저장소 주소뿐" '! tr -d "\r" < $T/req | grep -vE "^(GET /repos/rifling2617/Drawing_Time/releases/latest HTTP/1.1|Accept: application/vnd.github\+json|User-Agent: Drawing_Time|Host: 127.0.0.1:8931|Connection: Keep-Alive|)$"'
xdotool mousemove 1330 41; sleep .5; import -window root $T/hot.png; xdotool click 1; sleep 2.5; ok "누르면 공식 다운로드 페이지만 엶(답 속의 주소는 무시)" '[ "$(cat $URL)" = https://github.com/rifling2617/Drawing_Time/releases/latest ]'
go v$NEW; ok "다시 켜도 단추는 남음" pill; unreg updateTold
for m in v$CUR v$((CUR-1)) 404 403 429 500 503 html big empty bytes cut reset 302; do go $m; ok "답이 $m이면 조용함" fails; done
go v$NEW tls; ok "인증서가 가짜면 믿지 않음" '! pill && [ -z "$(reg updateTold)" ] && [ ! -f $T/req ]'
go v$NEW plain _Demo; ok "체험판은 확인하지 않음" '[ ! -f $T/req ]'
go hang plain '' 3; ok "서버가 답하지 않아도 앱은 바로 뜨고 움직임" '[ -f $T/req ] && ! pill && import -window root -crop 60x30+1500+84 +repage $T/a.png && [ "$(convert $T/a.png -format %k info:)" -gt 3 ]'
kill $S; go v$NEW; ok "인터넷이 없으면 조용함" '! pill && [ -z "$(reg updateTold)" ] && pgrep -f Drawing_Time.exe >/dev/null'
serve; sleep 58; ok "1분 뒤 연결되면 그때 알림" pill
kill $S; unreg updateTold; kill_wine; echo "실패 $F"; echo $T; exit $F
