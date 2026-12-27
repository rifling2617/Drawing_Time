#include "core.h"
#include "quotes.h"
#include <set>
#include <cstdlib>
static int fails;
static void ok(const char *t, bool v) { printf("%s %s\n", v ? "PASS" : "FAIL", t); fails += !v; }
static i64 run(Tracker &t, i64 &now, int ms, bool pen, bool front) {
    i64 s = 0; for (int i = 0; i < ms; i += 100) { now += 100; if (pen) s += t.contact(&t, true, now, front); else s += t.advance(now, front); } return s; }
static bool motion(int kind) {     // 0 떨림, 1 획, 2 순번만 증가, 3 바이트 경계에서 떨림, 4 가로로 천천히
    Motion m; bool r = false; int x = 25600; srand(3);
    for (int i = 0; i < 400; i++) {
        int j = rand() % 7 - 3; unsigned char b[10] = {16, 0x20};
        int px = kind == 1 ? x + i * 37 + rand() % 9 : kind == 4 ? x + i * 2 + rand() % 2 : kind == 3 ? 25600 + j : 25700 + j;
        b[2] = px; b[3] = px >> 8; b[4] = 90 + j; b[9] = kind == 2 ? i : 0;
        r |= m.feed(b, 10, i * 5);
    } return r; }
int main() {
    int d = dayOf(2026, 12, 23), y, m, dd; civil(d, y, m, dd);
    ok("날짜 왕복", y == 2026 && m == 12 && dd == 23 && dayOf(1970, 1, 1) == 0);
    ok("주 시작은 월요일", weekStart(d) == dayOf(2026, 12, 21) && weekStart(dayOf(2026, 12, 27)) == dayOf(2026, 12, 21) && weekStart(dayOf(2026, 12, 28)) == dayOf(2026, 12, 28));
    ok("월 일수", monthDays(d) == 31 && monthDays(dayOf(2028, 2, 5)) == 29 && monthStart(d) == dayOf(2026, 12, 1));
    Log l; l.ms[d] = 3600000; l.ms[dayOf(2026, 12, 21)] = 1800000; l.ms[dayOf(2026, 12, 20)] = 60000; l.ms[dayOf(2026, 11, 30)] = 999000;
    ok("주 합계와 월 합계", l.week(d) == 5400000 && l.month(d) == 5460000);
    int jan = dayOf(2027, 1, 1); l.ms[jan] = 1000; l.ms[dayOf(2026, 12, 31)] = 2000; ok("해를 넘는 주", l.week(jan) == 3000 && l.month(jan) == 1000);
    Log r; r.parse(l.text()); ok("저장 왕복", r.ms == l.ms);
    Log bad; bad.parse("garbage\n2026-13-01 5\n2026-12-01 -4\n2026-12-02 999999\n2026-12-03 60\r\n2026-12-0"); ok("깨진 줄은 건너뜀", bad.ms.size() == 1 && bad.day(dayOf(2026, 12, 3)) == 60000);
    { Tracker t; i64 n = 1000; ok("펜이 없으면 오르지 않음", run(t, n, 60000, false, true) == 0); }
    { Tracker t; i64 n = 1000; run(t, n, 100, true, true); ok("그리면 실제 시간만큼 오름", run(t, n, 60000, true, true) == 60000);
      n += 37; i64 s = t.contact(&t, false, n, true); ok("뗀 순간까지만 더함", s == 37 && !t.counting); ok("떼면 바로 멈춤", run(t, n, 60000, false, true) == 0);
      t.contact(&t, true, n, true); ok("다시 대면 이어서 오름", run(t, n, 5000, true, true) == 5000);
      ok("신호가 끊기면 0.3초 안에 멈춤", run(t, n, 60000, false, true) == HOLD_MS && !t.counting);
      t.contact(&t, true, n, true); ok("다른 프로그램으로 가면 바로 멈춤", run(t, n, 5000, true, false) == 0);
      s = t.advance(n + 3600000, true); ok("절전 뒤 한꺼번에 오르지 않음", s <= HOLD_MS); }
    { Tracker t; i64 n = 1000; run(t, n, 100, true, true); i64 s = t.contact(&t, false, n - 40, true); ok("늦게 읽은 뗀 신호가 시간을 되돌리거나 두 번 더하지 않음", s == 0 && !t.counting && t.contact(&t, true, n + 50, true) == 0 && t.advance(n + 60, true) == 10); }
    { Tracker t; int a, b; t.contact(&a, true, 1000, true); t.contact(&b, false, 1010, true); ok("다른 장치의 뗀 신호는 무시", t.counting); t.contact(&a, false, 1020, true); ok("닿은 장치가 떼면 멈춤", !t.counting); }
    { unsigned char r[21] = {0xDC, 0x1E, 0, 0x41}; bool on = wacomTip(r, 21) == 1; r[3] = 0x40; bool hover = wacomTip(r, 21) == 0; r[3] = 0; bool away = wacomTip(r, 21) == 0; r[1] = 0x10;
      ok("와콤 신호의 접촉, 띄움, 다른 형식 구분", on && hover && away && wacomTip(r, 21) == -1 && wacomTip(r, 10) == -1); }
    { Tracker t; i64 n = 1000; ok("그림 프로그램 밖에서 쓴 펜은 세지 않음", run(t, n, 20000, true, false) == 0 && run(t, n, 1000, false, true) == 0); }
    ok("올려 둔 펜의 떨림은 움직임이 아님", !motion(0)); ok("획은 움직임", motion(1)); ok("순번만 느는 보고는 움직임이 아님", !motion(2));
    ok("바이트 경계의 떨림도 움직임이 아님", !motion(3)); ok("느린 가로선도 움직임", motion(4));
    { auto j = [](const char *tag) { return latestVersion(std::string("{\"url\":\"x\",\"tag_name\":") + tag + ",\"name\":\"a\"}"); };
      ok("최신 버전 번호 읽기", j("\"v14\"") == 14 && latestVersion("{\n  \"tag_name\" : \"v120\"\n}") == 120);
      ok("모르는 형식의 답은 무시", !j("\"v14-beta\"") && !j("\"14\"") && !j("\"v\"") && !j("\"v-3\"") && !j("\"v0\"") && !j("\"v99999999999\"") && !j("null") && !latestVersion("") && !latestVersion("{\"tag_name\"") && !latestVersion("{\"tag_name\":\"v14") && !latestVersion("<html>v14</html>"));
      ok("설명 글에 적힌 가짜 항목에 속지 않음", latestVersion("{\"body\":\"\\\"tag_name\\\":\\\"v99\\\"\",\"tag_name\":\"v13\"}") == 13); }
    ok("시간 표기", hm(59 * 60000) == L"59분" && hm(3600000) == L"1시간" && hm(8040000) == L"2시간 14분");
    { const int n = sizeof QUOTES / sizeof *QUOTES; bool uniq = true, adj = true, stable = true; int same = 0, prev = -1;
      for (int day = d; day < d + 400; day++) { std::set<int> seen;
        for (int s = 0; s < 144; s++) { int q = quoteAt(day, s, n); if (s < n) uniq &= seen.insert(q).second; adj &= q != prev && q >= 0 && q < n; prev = q; same += s < n && q == quoteAt(day + 1, s, n); } }
      stable = quoteAt(d, 77, n) == quoteAt(d, 77, n);
      ok("명언 100개 이상", n >= 100); ok("한 바퀴 안에서 겹치지 않음(400일)", uniq); ok("같은 명언이 이어지지 않음", adj); ok("다시 켜도 같은 순서", stable); ok("날마다 순서가 다름", same < 400 * n / 50); }
    printf("실패 %d\n", fails); return fails != 0; }
