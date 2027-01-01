#include "core.h"
#include "theme.h"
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
    // ---- 입력 검증: 형식이 조금이라도 다르면 읽지 않고 손상으로 알린다 ----
    { auto rej = [](const std::string &t) { Log l; return !l.parse(t) && l.ms.empty(); };
      ok("없는 날짜를 다른 날로 바꿔 읽지 않음", rej("2026-02-30 100\n") && rej("2026-02-29 100\n") && rej("2026-04-31 5\n") && !rej("2024-02-29 100\n"));
      { Log l; l.parse("2026-03-02 7200\n2026-02-30 5\n"); ok("없는 날짜가 진짜 기록을 덮지 않음", l.day(dayOf(2026, 3, 2)) == 7200000); }
      ok("줄바꿈이 사라져 붙은 두 줄은 손상", rej("2026-12-01 100 2026-12-02 200\n") && rej("2026-12-01 1002026-12-02 200\n") && rej("2026-12-01 100abc\n"));
      ok("수식, SQL, HTML, 빈 값, 음수, 넘치는 값", rej("=1+1\n") && rej("'; DROP TABLE x;--\n") && rej("<script>alert(1)</script>\n") && rej(" \n") && rej("2026-12-01 \n") && rej("2026-12-01 -5\n") && rej("2026-12-01 90001\n") && rej("2026-12-01 99999999999999999999\n") && rej("99999999999-1-1 5\n"));
      ok("아주 긴 줄과 0으로 채워진 파일", rej(std::string(1 << 20, '9')) && rej(std::string(4096, '\0')));
      ok("버전 답의 수식, 음수, 다른 항목에 숨긴 태그", !latestVersion("{\"tag_name\":\"v17=cmd\"}") && !latestVersion("{\"tag_name\":\"v-5\"}") && !latestVersion("{\"tag_name\":\"=v17\"}") && !latestVersion("{\"tag_name\":\"\"}") && !latestVersion("{\"tag_name\":null}") && latestVersion("{\"body\":\"\\\"tag_name\\\": \\\"v99\\\"\",\"tag_name\":\"v16\"}") == 16); }
    { Tracker t; i64 n = 1000; ok("펜이 없으면 오르지 않음", run(t, n, 60000, false, true) == 0); }
    { Tracker t; i64 n = 1000; run(t, n, 100, true, true); ok("그리면 실제 시간만큼 오름", run(t, n, 60000, true, true) == 60000);
      n += 37; i64 s = t.contact(&t, false, n, true); ok("뗀 순간까지만 더함", s == 37 && !t.counting); ok("떼면 바로 멈춤", run(t, n, 60000, false, true) == 0);
      t.contact(&t, true, n, true); ok("다시 대면 이어서 오름", run(t, n, 5000, true, true) == 5000);
      ok("신호가 끊기면 0.3초 안에 멈춤", run(t, n, 60000, false, true) == HOLD_MS && !t.counting);
      t.contact(&t, true, n, true); ok("다른 프로그램으로 가면 바로 멈춤", run(t, n, 5000, true, false) == 0);
      s = t.advance(n + 3600000, true); ok("절전 뒤 한꺼번에 오르지 않음", s <= HOLD_MS); }
    { Tracker t; i64 n = 1000; run(t, n, 100, true, true); i64 s = t.contact(&t, false, n - 40, true); ok("늦게 읽은 뗀 신호가 시간을 되돌리거나 두 번 더하지 않음", s == 0 && !t.counting && t.contact(&t, true, n + 50, true) == 0 && t.advance(n + 60, true) == 10); }
    { Tracker t; int a, b; t.contact(&a, true, 1000, true); t.contact(&b, false, 1010, true); ok("다른 장치의 뗀 신호는 무시", t.counting); t.contact(&a, false, 1020, true); ok("닿은 장치가 떼면 멈춤", !t.counting); }
    // ---- 뗀 뒤 멈추기까지(idle) ----
    { Tracker t; t.idle = 10000; i64 n = 1000; run(t, n, 100, true, true); n += 50; t.contact(&t, false, n, true); ok("떼도 10초 동안은 작업중", t.counting); ok("뗀 뒤 딱 10초만 더함", run(t, n, 60000, false, true) == 10000 && !t.counting);
      ok("한 번 멈추면 다시 그을 때까지 그대로", run(t, n, 60000, false, true) == 0); i64 s = t.contact(&t, true, n, true); ok("쉰 시간은 다시 그어도 더하지 않음", s == 0 && t.counting); }
    { Tracker t; t.idle = 10000; i64 n = 1000, s = 0, a = n; for (int i = 0; i < 20; i++) { s += run(t, n, 500, true, true); n += 1; s += t.contact(&t, false, n, true); s += run(t, n, 7000, false, true); } ok("긋고 생각하고 긋기를 되풀이하면 끊기지 않고 셈", s >= n - a - 100 && s <= n - a && t.counting); }
    { Tracker t; t.idle = 3000; i64 n = 1000; run(t, n, 100, true, true); t.contact(&t, false, n, true); i64 s = run(t, n, 2900, false, true); ok("3초를 고르면 3초만", s == 2900 && t.counting && run(t, n, 9000, false, true) == 100); }
    { Tracker t; t.idle = 10000; i64 n = 1000; run(t, n, 100, true, true); t.contact(&t, false, n, true); run(t, n, 1000, false, true); ok("기다리는 중에 다른 창으로 가면 바로 멈춤", run(t, n, 100, false, false) == 0 && !t.counting); ok("돌아와도 다시 긋기 전에는 오르지 않음", run(t, n, 5000, false, true) == 0 && !t.counting); }
    { Tracker t; t.idle = 10000; i64 n = 1000, s = 0; run(t, n, 100, true, true); for (int i = 0; i < 6000; i++) { n += 5; s += t.contact(&t, false, n, true); } ok("띄운 펜이 신호를 계속 보내도 늘어나지 않음", s == 10005 && !t.counting); }
    { Tracker t; t.idle = 10000; i64 n = 1000; for (int i = 0; i < 100; i++) t.contact(&t, false, n += 100, true); ok("긋지 않고 띄우기만 하면 시작하지 않음", !t.counting && t.advance(n + 500, true) == 0); }
    { Tracker t; t.idle = 10000; i64 n = 1000; run(t, n, 100, true, true); ok("뗀 신호 없이 끊겨도 마지막 신호부터 10초", run(t, n, 60000, false, true) == 10000 && !t.counting); }
    { Tracker t; t.idle = 30000; i64 n = 1000; run(t, n, 100, true, true); t.contact(&t, false, n, true); ok("기다리다 절전해도 고른 시간까지만", t.advance(n + 3600000, true) == 30000 && !t.counting); }
    { Tracker t; t.idle = 10000; i64 n = 1000; run(t, n, 1000, true, true); i64 up = n + 60, s = t.advance(n += 100, true); s += t.contact(&t, false, up, true); s += run(t, n, 60000, false, true); ok("늦게 읽은 뗀 신호는 실제로 뗀 때부터 셈", s == 60 + 10000); }
    ok("고를 수 있는 시간과 기본값", idleSec(0) == 0 && idleSec(3) == 3 && idleSec(30) == 30 && idleSec(IDLE_DEF) == IDLE_DEF && IDLE_DEF == 10); ok("이상한 저장값은 기본값", idleSec(7) == IDLE_DEF && idleSec(4000000000u) == IDLE_DEF);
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
    ok("1분 미만은 초, 그린 적이 없을 때만 0분", hm(0) == L"0분" && hm(1) == L"1초" && hm(45999) == L"45초" && hm(59999) == L"59초" && hm(60000) == L"1분" && hm(119999) == L"1분");
    { bool same = true; for (i64 v = 0; v < 7500000; v += 250) same &= (hm(v) == hm(v + 250)) == (shownTime(v) == shownTime(v + 250)); ok("시간 글이 바뀔 때만 화면을 다시 그리는 번호도 바뀜", same); }
    { const int n = sizeof QUOTES / sizeof *QUOTES; bool uniq = true, adj = true, stable = true; int same = 0, prev = -1;
      for (int day = d; day < d + 400; day++) { std::set<int> seen;
        for (int s = 0; s < 144; s++) { int q = quoteAt(day, s, n); if (s < n) uniq &= seen.insert(q).second; adj &= q != prev && q >= 0 && q < n; prev = q; same += s < n && q == quoteAt(day + 1, s, n); } }
      stable = quoteAt(d, 77, n) == quoteAt(d, 77, n);
      ok("명언 100개 이상", n >= 100); ok("한 바퀴 안에서 겹치지 않음(400일)", uniq); ok("같은 명언이 이어지지 않음", adj); ok("다시 켜도 같은 순서", stable); { bool good = true; for (int m : QUOTE_MINS) { int p = -1; for (int day = d; day < d + 400; day++) for (int s = 0; s < DAY_MIN / m; s++) { int q = quoteAt(day, s, n, m); good &= q >= 0 && q < n && q != p; p = q; } } ok("어떤 간격을 골라도 바뀔 때마다 다른 명언(400일)", good);
        std::set<int> yr; for (int day = d; day < d + 2 * n; day++) yr.insert(quoteAt(day, 0, n, DAY_MIN)); ok("하루에 하나씩이어도 모든 명언이 나옴", (int)yr.size() == n); ok("이상한 간격 값은 10분", quoteMin(0) == 10 && quoteMin(45) == 10 && quoteMin(DAY_MIN) == DAY_MIN && quoteMin(4000000000u) == 10); }
      ok("날마다 순서가 다름", same < 400 * n / 50); }
    { double lo = 99, on = 99, gap = 99, bright = 0, brightPale = 0; bool diff = true; auto eq = [](Rgb a, Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; };      // WCAG 2.1 AA: 보통 크기의 글자는 4.5 이상
      for (int dark = 0; dark < 2; dark++) for (int t = 0; t < THEME_N; t++) { Palette p = palette(t, dark); for (Rgb b : { p.bg, p.fill, p.hov, p.pale }) for (Rgb a : { p.ink, p.tx, p.sub, p.accTx }) lo = std::min(lo, contrast(a, b));
          const Rgb pairs[][2] = { { p.onAcc, p.acc }, { p.onAcc, p.accHot }, { p.ink, p.bar }, { p.ink, p.barHot }, { p.red, p.bg }, { p.red, p.fill } };
          for (auto &q : pairs) on = std::min(on, contrast(q[0], q[1]));
          on = std::min(on, contrast({ 255, 255, 255 }, p.tip)); gap = std::min(gap, contrast(p.edge, p.bg));
          if (dark) { bright = std::max(bright, lumOf(p.bg)); brightPale = std::max(brightPale, lumOf(p.pale)); }
          for (int u = 0; u < t; u++) diff &= !eq(p.acc, palette(u, dark).acc);
          diff &= !eq(p.bg, palette(t, !dark).bg); if (!t) for (Rgb c : { p.bg, p.fill, p.pale, p.ink, p.sub, p.accTx, p.bar }) diff &= c.r == c.g && c.g == c.b; }
      printf("INFO 가장 낮은 글자 대비 %.2f, 강조색과 막대 위 %.2f, 테두리 %.2f\n", lo, on, gap); ok("테마 8가지의 밝은 모드와 어두운 모드에서 글자 대비가 모두 4.5 이상", lo >= 4.5 && on >= 4.5); ok("어두운 모드의 바탕은 어두움", bright < .02 && brightPale < .06); ok("테마마다 색이 다르고 시스템은 흑백", diff); }
    printf("실패 %d\n", fails); return fails != 0; }
