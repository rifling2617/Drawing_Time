// Integration Test: 입력, 시간 계산, 저장, 설정, 화면을 실제 앱 코드로 이어서 확인한다. Windows나 Wine에서 실행한다.
// 임시 폴더와 체험용 설정(DrawTimeDemo)만 쓰므로 실제 기록을 건드리지 않는다.
#define wWinMain appMain
#include "main.cpp"
#include <psapi.h>
#undef wWinMain
static int fails; static FILE *out;
static void ok(const char *t, bool v) { fprintf(out, "%s %s\n", v ? "PASS" : "FAIL", t); fails += !v; }
static void put(const W &name, const std::string &s) { HANDLE f = CreateFileW((g_dir + name).c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); DWORD n; WriteFile(f, s.data(), (DWORD)s.size(), &n, 0); CloseHandle(f); }
static std::string get(const W &name) { HANDLE f = CreateFileW((g_dir + name).c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) return "없음"; std::string s(GetFileSize(f, 0), 0); DWORD n = 0; ReadFile(f, &s[0], (DWORD)s.size(), &n, 0); CloseHandle(f); return s; }
static void fresh() { DeleteFileW((g_dir + L"\\record.txt").c_str()); DeleteFileW((g_dir + L"\\record_damaged.txt").c_str()); DeleteFileW((g_dir + L"\\record_backup.txt").c_str()); g_saveFail = -1; g_log.ms.clear(); g_track = Tracker(); g_dirty = g_loadFailed = false; }
static i64 stroke(Dev &d, int ms, BYTE status) {        // 보고를 5ms마다 보낸다
    BYTE r[64] = { 0xDC, 0x1E }; i64 a = g_log.day(g_day), t = now(); for (int i = 0; now() - t < ms; i++) { r[3] = status; r[4] = (BYTE)(i * 37); r[7] = (BYTE)(i * 11); onHid(d, r, sizeof r); Sleep(5); }
    r[3] = 0x40; onHid(d, r, sizeof r); return g_log.day(g_day) - a;
}
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int) {
    out = _wfopen(L"test_app.txt", L"w"); g_inst = hi; ULONG_PTR tok; GdiplusStartupInput gi; GdiplusStartup(&tok, &gi, 0); loadFonts();
    wchar_t p[MAX_PATH]; GetTempPathW(MAX_PATH, p); g_dir = W(p) + L"DrawTimeTest"; CreateDirectoryW(g_dir.c_str(), 0); g_day = today(); g_tablet = true;
    WNDCLASSW c{}; c.lpfnWndProc = DefWindowProcW; c.hInstance = hi; c.lpszClassName = L"T"; RegisterClassW(&c); const DWORD ex = WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    for (HWND *w : { &g_wnd, &g_toast, &g_mini, &g_miniX }) *w = CreateWindowExW(ex, L"T", L"", WS_POPUP, 0, 0, 10, 10, 0, 0, hi, 0);
    // ---- 펜 신호에서 기록까지 ----
    ok("hid.dll을 시스템 폴더에서 불러옴", loadHid());
    { wchar_t m[MAX_PATH] = L"", s[MAX_PATH]; GetModuleFileNameW(GetModuleHandleW(L"hid.dll"), m, MAX_PATH); GetSystemDirectoryW(s, MAX_PATH); ok("불러온 hid.dll의 위치", !_wcsnicmp(m, s, wcslen(s))); }
    Dev d{}; d.h = (HANDLE)1; d.kind = 1; d.wacom = true; d.m = Motion(); fresh();
    tick(); g_front = true;                    // 첫 tick이 앞 창을 확인하므로 그 뒤에 정한다
    i64 s = stroke(d, 500, 0x41); ok("와콤 신호로 그은 0.5초가 기록됨(오차 40ms)", s > 460 && s < 540); fprintf(out, "INFO %lld ms\n", (long long)s); ok("떼면 멈춤 상태", !g_track.counting);
    i64 v = g_log.day(g_day); Sleep(200); addTime(g_track.advance(now(), g_front)); ok("뗀 뒤에는 그대로", g_log.day(g_day) == v);
    ok("띄운 펜은 세지 않음", stroke(d, 300, 0x40) == 0 && g_front); g_front = false; ok("그림 프로그램 밖의 펜은 세지 않음", stroke(d, 300, 0x41) == 0); g_front = true;
    { Dev h{}; h.h = (HANDLE)2; h.kind = 1; h.m = Motion(); BYTE r[16]; i64 a = g_log.day(g_day); g_exact = now(); for (int i = 0; i < 60; i++) { for (BYTE &b : r) b = (BYTE)(i * 7); onHid(h, r, 16); Sleep(2); } ok("접촉을 아는 펜이 있으면 움직임으로 또 세지 않음", g_log.day(g_day) == a);
      g_exact = -100000; for (int i = 0; i < 60; i++) { for (int k = 0; k < 16; k++) r[k] = (BYTE)(i * i * 7 + k); onHid(h, r, 16); Sleep(5); } ok("접촉을 모르는 태블릿은 움직임으로 셈", g_log.day(g_day) > a); }
    // ---- 마우스 ----
    { static bool can = true; auto yes = +[]() { return can; }; auto drag = [&](int ms, USHORT dn, USHORT up, bool move = true) { RAWMOUSE m{}; i64 a = g_log.day(g_day), t0 = now(); m.usButtonFlags = dn; onMouse(m, yes); m.usButtonFlags = 0; m.lLastX = move; while (now() - t0 < ms) { onMouse(m, yes); addTime(g_track.advance(now(), g_front)); Sleep(5); } m.lLastX = 0; m.usButtonFlags = up; onMouse(m, yes); return g_log.day(g_day) - a; };
      const USHORT D = RI_MOUSE_LEFT_BUTTON_DOWN, U = RI_MOUSE_LEFT_BUTTON_UP; g_demo = false; g_front = true; g_track = Tracker(); g_input = IN_PEN; g_tablet = false; ok("펜만 고르면 마우스는 세지 않음", drag(300, D, U) == 0); ok("펜만 고르고 태블릿이 없으면 안내", noTablet());
      g_input = IN_MOUSE; i64 v1 = drag(500, D, U); fprintf(out, "INFO 마우스 %lld ms\n", (long long)v1); ok("마우스를 고르면 그은 시간만큼 셈", v1 > 450 && v1 < 550 && !g_track.counting && !noTablet()); i64 z = g_log.day(g_day); Sleep(150); addTime(g_track.advance(now(), g_front)); ok("마우스를 떼면 즉시 멈춤", g_log.day(g_day) == z);
      ok("누르지 않고 움직이면 세지 않음", drag(200, 0, 0) == 0); ok("누른 채 가만히 있으면 세지 않음", drag(400, D, U, false) == 0); ok("오른쪽 버튼은 세지 않음", drag(200, RI_MOUSE_RIGHT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_UP) == 0); can = false; ok("캔버스 밖에서 누른 끌기는 세지 않음", drag(200, D, U) == 0); can = true; g_front = false; ok("그림 프로그램이 뒤에 있으면 세지 않음", drag(200, D, U) == 0); g_front = true;
      g_input = IN_BOTH; { RAWMOUSE m{}; BYTE r[64] = { 0xDC, 0x1E }; r[3] = 0x41; i64 a = g_log.day(g_day), t0 = now(); m.usButtonFlags = D; onMouse(m, yes); m.usButtonFlags = 0; m.lLastX = 1; while (now() - t0 < 500) { onMouse(m, yes); onHid(d, r, sizeof r); Sleep(5); } r[3] = 0x40; onHid(d, r, sizeof r); m.usButtonFlags = U; onMouse(m, yes); a = g_log.day(g_day) - a; ok("펜과 마우스가 함께 와도 두 배로 세지 않음", a > 450 && a < 550); }
      { RAWMOUSE m{}; m.usButtonFlags = D; m.lLastX = 1; onMouse(m, yes); g_miniDrag = true; m.usButtonFlags = 0; i64 a = g_log.day(g_day); for (int i = 0; i < 20; i++) { onMouse(m, yes); Sleep(5); } g_miniDrag = false; ok("작은 시간 창을 옮기는 동안은 세지 않음", g_log.day(g_day) - a < 30); g_mouseDown = false; }
      g_demo = true; setInput(IN_MOUSE); ok("고른 도구를 저장", getNum(L"input", 9) == IN_MOUSE); setInput(IN_PEN); g_demo = false; g_tablet = true; g_track = Tracker(); }
    // ---- 뗀 뒤 멈추기까지 ----
    { g_demo = true; const wchar_t *K = L"Software\\DrawTimeDemo"; RegDeleteKeyValueW(HKEY_CURRENT_USER, K, L"idle"); ok("고르지 않았으면 기본 10초", idleSec(getNum(L"idle", IDLE_DEF)) == 10);
      bool all = true; for (int i = 0; i < 4; i++) { setAct(S_IDLE + i); all &= idleNow() == IDLE_S[i] && getNum(L"idle", 99) == (DWORD)IDLE_S[i]; } ok("네 가지를 고르면 바로 적용되고 저장됨", all); g_demo = false;
      g_front = true; g_input = IN_PEN; g_track = Tracker(); g_track.idle = 3000; i64 a = stroke(d, 500, 0x41); bool on = g_track.counting && miniNote() == L"작업중..."; i64 b0 = g_log.day(g_day), t0 = now(); while (now() - t0 < 4000) { BYTE r[64] = { 0xDC, 0x1E }; r[3] = 0x40; onHid(d, r, sizeof r); addTime(g_track.advance(now(), g_front)); Sleep(10); } i64 more = g_log.day(g_day) - b0;
      fprintf(out, "INFO 뗀 뒤 더 센 시간 %lld ms\n", (long long)more); ok("3초: 떼도 작업중으로 보이고 3초 뒤 멈춤", a > 450 && a < 550 && on && more > 2950 && more < 3050 && !g_track.counting && miniNote() == L"멈춤");
      stroke(d, 200, 0x41); g_front = false; b0 = g_log.day(g_day); addTime(g_track.advance(now(), g_front)); ok("기다리다 다른 창으로 가면 바로 멈춤", g_log.day(g_day) == b0 && !g_track.counting); g_front = true; g_track = Tracker(); }
    // ---- 저장과 복구 ----
    fresh(); g_log.ms[g_day] = 754321; g_log.ms[g_day - 1] = 60000; g_dirty = true; save(); std::string f = get(L"\\record.txt"); g_log.ms.clear(); load(); ok("저장하고 다시 읽음", g_log.day(g_day) == 754000 && g_log.day(g_day - 1) == 60000 && !g_loadFailed);
    ok("임시 파일이 남지 않음", get(L"\\record.txt.tmp") == "없음"); ok("정상 기록이면 손상 보관본을 만들지 않음", get(L"\\record_damaged.txt") == "없음");
    fresh(); put(L"\\record.txt", "2026-12-01 100\r\n\r\n2026-12-02 200\r\n"); load(); ok("메모장에서 고친 줄바꿈도 읽음", g_log.ms.size() == 2 && get(L"\\record_damaged.txt") == "없음");
    fresh(); std::string bad("2026-12-01 100\n\0\0\0\0%n%n\xff\n", 24); put(L"\\record.txt", bad); load(); g_dirty = true; save(); ok("손상된 기록은 원본을 남김", g_log.day(dayOf(2026, 12, 1)) == 100000 && get(L"\\record_damaged.txt") == bad);
    fresh(); put(L"\\record.txt", std::string(5 << 20, 'x')); load(); g_log.ms[g_day] = 1000; g_dirty = true; save(); ok("비정상적으로 큰 기록은 읽지도 덮어쓰지도 않음", g_loadFailed && get(L"\\record.txt").size() == 5u << 20);
    fresh(); { put(L"\\record.txt", "2026-12-01 100\n"); HANDLE h = CreateFileW((g_dir + L"\\record.txt").c_str(), GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0); load(); bool lf = g_loadFailed; CloseHandle(h); g_log.ms[g_day] = 1000; g_dirty = true; save(); ok("잠겨서 못 읽은 기록을 덮어쓰지 않음", lf && get(L"\\record.txt") == "2026-12-01 100\n"); }
    fresh(); W keep = g_dir; g_dir += L"\\nofolder"; g_dirty = true; save(); ok("저장 실패 시 다음에 다시 시도", g_dirty); bool early = saveBad(); g_saveFail -= 16000; save(); ok("저장이 15초 넘게 안 되면 화면에 알림", !early && saveBad()); g_dir = keep; save(); ok("다시 저장되면 알림이 사라짐", !saveBad() && !g_dirty); fresh();
    // ---- 예비본으로 복원 ----
    { const char *good = "2026-12-01 100\n2026-12-02 200\n2026-12-03 300\n"; put(L"\\record.txt", good); load(); ok("켤 때 정상 기록의 예비본을 만듦", get(L"\\record_backup.txt") == good);
      for (auto &b : { std::string(), std::string(64, '\0'), std::string("2026-12-01 100\n2026-12-0"), std::string("\xff\xfe쓰레기\n") }) { put(L"\\record.txt", b); g_log.ms.clear(); g_dirty = false; load(); ok("손상된 기록을 예비본에서 되살림(비었음, 0으로 채움, 잘림, 쓰레기)", get(L"\\record.txt") == good && get(L"\\record_damaged.txt") == b && get(L"\\record_backup.txt") == good); }
      put(L"\\record.txt", "2026-12-01 150\n2026-12-02 2\xff\n"); g_log.ms.clear(); g_dirty = false; load(); ok("읽힌 날은 그대로 두고 못 읽은 날만 채움", g_log.day(dayOf(2026, 12, 1)) == 150000 && g_log.day(dayOf(2026, 12, 2)) == 200000 && g_log.day(dayOf(2026, 12, 3)) == 300000);
      put(L"\\record.txt", "2026-12-09 9\n"); g_log.ms.clear(); g_dirty = false; load(); ok("기록이 갑자기 짧아지면 예비본을 덮지 않음", get(L"\\record_backup.txt") == good && g_log.ms.size() == 1);
      DeleteFileW((g_dir + L"\\record.txt").c_str()); g_log.ms.clear(); g_dirty = false; load(); ok("직접 지운 기록은 저절로 되살리지 않음", g_log.ms.empty() && !g_loadFailed); CopyFileW((g_dir + L"\\record_backup.txt").c_str(), (g_dir + L"\\record.txt").c_str(), FALSE); load(); ok("예비본을 record.txt로 복사하면 전부 돌아옴", g_log.ms.size() == 3 && g_log.week(dayOf(2026, 12, 2)) == 600000); fresh(); }
    // ---- 설정과 화면 ----
    g_demo = true;
    setMini(3); setMini(5); setAct(S_MINI); ok("작은 시간을 다시 켜면 쓰던 위치", g_miniPos == 3 && getNum(L"mini", 9) == 3); setMini(0);
    setStr(L"apps", L"my paint.exe|b.exe"); ok("추가한 프로그램 판정", isApp(L"my paint.exe") && isApp(L"b.exe") && !isApp(L"paint.exe") && !isApp(L"notepad.exe")); setAct(S_CLEARAPPS); ok("추가한 프로그램 지우기", getStr(L"apps").empty() && !isApp(L"b.exe"));
    { for (int i = 0; i < 300; i++) { g_other = L"my long paint program " + std::to_wstring(i) + L".exe"; addApp(); } bool all = true; for (int i = 0; i < 300; i++) all &= isApp(L"my long paint program " + std::to_wstring(i) + L".exe"); ok("프로그램을 300개 추가해도 앞의 것이 지워지지 않음", all); setAct(S_CLEARAPPS); }
    setNum(L"miniLast", 4000000000u); setMini(5); setNum(L"miniLast", 4000000000u); setAct(S_MINI); ok("잘못된 설정값도 범위 안", g_miniPos >= 0 && g_miniPos < 5); setMini(0);
    { Canvas k(SW, SH); int bad = 0; for (g_setTab = 0; g_setTab < 3; g_setTab++) { g_setY = 0; drawSettings(*k.g, SH); bad += g_spots.size() < 3 || g_setMax < 0; setScroll(99999); bad += g_setY != g_setMax; setScroll(-99999); bad += g_setY != 0; } g_setTab = 0; ok("설정 세 칸이 그려지고 끝까지 스크롤", !bad); }
    // ---- 글자 대비: WCAG 2.1 AA는 보통 크기의 글자에 4.5 이상을 요구한다 ----
    { auto lum = [](Color c) { auto f = [](int v) { double x = v / 255.; return x <= .03928 ? x / 12.92 : pow((x + .055) / 1.055, 2.4); }; return .2126 * f(c.GetR()) + .7152 * f(c.GetG()) + .0722 * f(c.GetB()); }; auto cr = [&](Color a, Color b) { double x = lum(a), y = lum(b); return (max(x, y) + .05) / (min(x, y) + .05); };
      const Color WH(255, 255, 255, 255), HOV(255, 234, 237, 240); double low = 99; for (Color t : { INK, SUB, BLUE }) for (Color b : { WH, LINE, PALE, HOV }) low = min(low, cr(t, b)); low = min(low, min(cr(WH, BLUE), cr(RED, WH))); fprintf(out, "INFO 가장 낮은 글자 대비 %.2f\n", low); ok("글자 대비가 모두 4.5 이상", low >= 4.5); }
    { HWND h = CreateWindowExW(ex, L"T", L"", WS_POPUP, 0, 0, 10, 10, 0, 0, hi, 0); auto aff = [&](const char *t) { SetLastError(0); BOOL b = SetWindowDisplayAffinity(h, 0x11); DWORD e = GetLastError(), v = 99; GetWindowDisplayAffinity(h, &v); fprintf(out, "INFO 방송 숨기기 %s: 빌드 %lu, 결과 %d, 오류 %lu, 값 0x%lx\n", t, winBuild(), b, e, v); SetWindowDisplayAffinity(h, 0); };
      aff("그리기 전"); { Canvas k(20, 20); k.show(h, { 0, 0 }); } aff("그린 뒤"); ShowWindow(h, SW_SHOWNOACTIVATE); aff("보인 뒤"); DestroyWindow(h); }
    // ---- 의견 보내기와 개발 기록 ----
    { setAct(S_COPY); W got; if (OpenClipboard(0)) { HANDLE m = GetClipboardData(CF_UNICODETEXT); if (m) { got = (wchar_t *)GlobalLock(m); GlobalUnlock(m); } CloseClipboard(); } ok("메일 주소를 복사", g_copied && got == DEV_MAIL); setAct(S_QUOTE); ok("다른 것을 누르면 복사 표시가 돌아옴", !g_copied); bool none = true; for (auto &e : HISTORY) none &= !*e.side; ok("개발 기록에 날짜가 없음", none); }
    // ---- 명언과 설명 풍선 ----
    { bool all = true; for (int i = 0; i < 4; i++) { setAct(S_QUOTE + i); all &= g_quoteMin == QUOTE_MINS[i] && getNum(L"quoteMin", 0) == (DWORD)QUOTE_MINS[i]; int q0 = g_quote; for (int k = 0; k < 5; k++) { nextQuote(); updateQuote(); all &= g_quote != q0; q0 = g_quote; } } ok("명언 간격을 고르면 저장되고, 어느 간격에서도 누를 때마다 바뀜", all); setAct(S_QUOTE);
      Canvas k(SW, SH); float mx = 0; for (auto &q : QUOTES) mx = max(mx, textW(*k.g, q.who, g_med, 11)); ok("명언 칸의 안내와 말한 사람이 겹치지 않음", mx + 8 + textW(*k.g, QUOTE_HINT, g_med, 11) <= P_W - 2 * PAD - 32);
      bool fit = true; int oi = g_input; g_demo = false; for (g_input = 0; g_input < 3; g_input++) { fit &= textW(*k.g, W(penName()) + L" 떼도 30초 동안은 타이머가 가고, 그 뒤에 멈춥니다.", g_med, 12) <= SW - 2 * SP; } g_input = oi; g_demo = true; ok("설명 글이 설정 창 폭 안", fit);
      g_setTab = 0; g_setY = 0; g_setFocus = -1; drawSettings(*k.g, SH); bool vis = true; int seen = 0; for (size_t i = 0; i < g_spots.size(); i++) { g_setFocus = (int)i; showFocus(SH); drawSettings(*k.g, SH); RectF r = g_spots[i].r; if (g_spots[i].id >= S_TASKBAR) vis &= r.Y >= STOP && r.GetBottom() <= SH; seen += g_spots[i].id >= S_INFO; } g_setFocus = -1; g_setY = 0; ok("Tab으로 고른 항목은 늘 화면 안에 있고 i도 고를 수 있음", vis && seen >= 2); }
    // ---- 큰 창 크기와 작은 창 위치 ----
    { g_max = false; bool fit = true; for (int w = 100; w < 2600; w += 90) for (int h = 100; h < 1500; h += 70) for (int side = 0; side < 2; side++) { g_size = fitSize(w, h, side); layout(); fit &= L.z > Z_MIN - .01f && L.z <= Z_MAX && L.by1 - L.by0 > 50 && L.box >= 150 + CAP && L.quote > L.by1 && L.in >= P_W - 2 * PAD - 1 && L.h - PAD - QUOTE_H >= L.quote - .1f; } ok("어떤 크기로 끌어도 칸이 겹치거나 너무 작아지지 않음", fit);
      defaultPos(); RECT a = { 300, 200, 300 + g_size.cx, 200 + g_size.cy }; bool anchor = true; for (int e : { 1, 2, 4, 8, 5, 6, 9, 10 }) for (int dd : { -900, -60, 60, 900 }) { resizeTo(e, a, dd, dd); RECT r = bigRect(); anchor &= (e & 1 ? r.right == a.right : r.left == a.left) && (e & 4 ? r.bottom == a.bottom : r.top == a.top); } ok("크기를 바꿀 때 반대편은 제자리", anchor);
      g_pos = { 50, 40 }; g_size = fitSize(700, 420, false); layout(); clampPos(); RECT b = bigRect(); savePos(); toggleMax(); RECT wk = workAt(b), m = bigRect(); ok("최대화하면 작업 영역을 채움", g_max && EqualRect(&wk, &m)); toggleMax(); RECT c2 = bigRect(); ok("다시 누르면 이전 크기와 위치", !g_max && EqualRect(&b, &c2));
      defaultPos(); g_pos = { b.left, b.top }; g_size = { b.right - b.left, b.bottom - b.top }; layout(); savePos(); defaultPos(); loadPos(); c2 = bigRect(); ok("크기와 위치를 기억", abs(c2.right - b.right) < 3 && abs(c2.bottom - b.bottom) < 3 && c2.left == b.left); setNum(L"w", 4000000000u); setNum(L"x", 900000); loadPos(); c2 = bigRect(); ok("잘못된 저장값도 화면 안", c2.right <= wk.right && c2.left >= wk.left && c2.bottom <= wk.bottom + 200); defaultPos(); savePos();
      Hit want[3] = { H_MIN, H_MAX, H_CLOSE }; int bar; bool hit = true; for (int i = 0; i < 3; i++) hit &= hitTest(L.mg + btnX(i) + 10, L.mg + 20, bar) == want[i]; ok("창 버튼 세 개의 위치", hit && edgeAt((int)((L.mg + 1) * g_scale), 200) == 1 && edgeAt((int)((L.mg + 100) * g_scale), 200) == 0);
      POINT p = { -5000, 99999 }; clampMini(p, 200, 34); ok("작은 창은 화면 밖에 남지 않음", p.x >= wk.left && p.y + 34 <= wk.bottom); keepAt({ 123, 45 }); ok("작은 창 위치 저장", g_custom && getNum(L"miniX", 0) == 123 && getNum(L"miniY", 0) == 45); setUnlock(true); bool u = !(GetWindowLongW(g_mini, GWL_EXSTYLE) & WS_EX_TRANSPARENT); setUnlock(false); ok("고정을 풀면 끌 수 있고 고정하면 클릭이 통과", u && (GetWindowLongW(g_mini, GWL_EXSTYLE) & WS_EX_TRANSPARENT)); setMini(3); resetPos(); ok("위치 처음으로: 직접 옮긴 위치를 지우고 위 가운데로", !g_custom && !getNum(L"miniCustom", 9) && g_miniPos == 0 && getNum(L"mini", 9) == 0); setMini(4); setMini(5); resetPos(); bool off = g_miniPos == 5; setAct(S_MINI); ok("위치 처음으로: 꺼 둔 작은 시간은 끈 채로, 켜면 위 가운데", off && g_miniPos == 0); }
    { W a; for (auto &e : ABOUT) { a += e.head; for (auto l : e.lines) a += l; } bool all = true; for (auto t : { L"만든 사람", L"만든 툴", L"만든 이유", L"GPLv3", DEV_NAME }) all &= a.find(t) != W::npos; ok("앱 정보에 만든 사람, 툴, 이유", all); ok("개발 기록 맨 위가 지금 버전", !wcscmp(HISTORY[0].head, APP_VERSION)); }
    // ---- 첫 실행 안내: 실제용에서 가상의 와콤 펜으로 끝까지 ----
    g_demo = false; g_front = false; g_tablet = false; g_exact = -100000; g_devs.clear(); g_guide = CreateWindowExW(0, L"T", L"", WS_POPUP, 0, 0, 10, 10, 0, 0, hi, 0); W oldApps = getStr(L"apps"); g_log.ms.clear();
    { g_input = IN_MOUSE; bool a = nextStep(ST_INPUT, 1) == ST_PEN && nextStep(ST_PEN, -1) == ST_INPUT; g_input = IN_PEN; ok("안내: 마우스를 고르면 태블릿 단계를 건너뜀", a && nextStep(ST_INPUT, 1) == ST_TABLET); }
    guideGo(ST_TABLET); ok("안내: 태블릿이 없으면 [다음] 대신 [잘 안 돼요]", !stepOk()); g_tablet = true; ok("안내: 태블릿을 꽂으면 통과", stepOk());
    auto wait = [](int ms) { i64 a = now(); while (now() - a < ms) { guideTick(); Sleep(10); } };
    Sleep(2100);                               // 메시지 없이 직접 넣는 신호라, 창을 만들 때의 메시지 시각을 늦은 신호로 보정하지 않게 한다
    guideGo(ST_PEN); stroke(d, 1000, 0x41); wait(1200); ok("안내: 1초만 그으면 아직 통과 아님", g_pracMs > 900 && g_pracMs < 1150 && !stepOk());
    stroke(d, 500, 0x40); ok("안내: 띄운 펜은 연습에서도 세지 않음", g_pracMs < 1150); stroke(d, 2200, 0x41); guideTick(); ok("안내: 떼자마자는 아직 확인 중", penDone() && !stepOk()); i64 pm = g_pracMs; wait(1200); ok("안내: 떼고 1초 멈춰 있으면 통과", stepOk() && g_pracMs == pm);
    ok("안내: 연습은 오늘 기록에 더하지 않음", g_log.day(g_day) == 0);
    guideGo(ST_APP); stroke(d, 300, 0x41); ok("안내: 그림 프로그램 밖에서는 오르지 않음", appGain() == 0); g_front = true; stroke(d, 3200, 0x41); wait(50); ok("안내: 그림 프로그램에서 3초 그으면 통과", stepOk() && g_appSeen); g_front = false;
    { setStr(L"apps", L"a.exe"); g_other = L"new paint.exe"; addApp(); ok("안내: 모르는 프로그램 추가", isApp(L"new paint.exe") && isApp(L"a.exe") && g_other.empty()); setStr(L"apps", oldApps); }
    { Canvas k(GW, GH); bool all = true; for (int in = 0; in < 3; in++) for (int st = ST_UNZIP; st < ST_COUNT; st++) for (int h2 = 0; h2 < 2; h2++) { g_input = in; g_gStep = st; g_gHelp = h2 && st >= ST_TABLET && st <= ST_APP; drawGuide(*k.g); for (auto &x : g_gSpots) all &= x.r.X >= 0 && x.r.GetBottom() <= GH && x.r.GetRight() <= GW; all &= !g_gSpots.empty(); } g_gHelp = false; g_input = IN_PEN; ok("안내: 모든 화면에 누를 수 있는 버튼이 있고 창 안에 있음", all); }
    { d.h = (HANDLE)1; W rp = reportText(); wchar_t un[256] = L"", cn[256] = L""; DWORD a1 = 256, a2 = 256; GetUserNameW(un, &a1); GetComputerNameW(cn, &a2); ok("결과 파일에 필요한 내용", rp.find(APP_VERSION) != W::npos && rp.find(L"펜으로 긋기: 성공") != W::npos && rp.find(L"[태블릿 신호]") != W::npos);
      ok("결과 파일에 사용자 이름, PC 이름, 경로가 없음", (!*un || rp.find(un) == W::npos) && (!*cn || rp.find(cn) == W::npos) && rp.find(L":\\") == W::npos && rp.find(L"\\Users") == W::npos); ok("결과 파일 쓰기", writeReport(g_dir + L"\\r.txt") && get(L"\\r.txt").compare(0, 3, "\xEF\xBB\xBF") == 0); fprintf(out, "%s", utf8(rp).c_str()); }
    { g_gStep = ST_DONE; { Canvas k(GW, GH); drawGuide(*k.g); } int n = (int)g_gSpots.size(); g_gFocus = 0; guideProc(g_guide, WM_KEYDOWN, VK_TAB, 0); bool a = g_gFocus == 1 % n; guideProc(g_guide, WM_KEYDOWN, VK_SHIFT, 0); guideProc(g_guide, WM_KEYDOWN, VK_TAB, 0); bool b = g_gFocus == 0; guideProc(g_guide, WM_KEYUP, VK_SHIFT, 0); guideProc(g_guide, WM_KEYDOWN, VK_TAB, 0);
      bool c2 = g_gFocus == 1 % n; guideProc(g_guide, WM_KEYDOWN, VK_SHIFT, 0); guideProc(g_guide, WM_KILLFOCUS, 0, 0); ok("Tab과 Shift+Tab으로 버튼 이동", n > 1 && a && b && c2 && !g_shift); g_gFocus = -1; }
    { bool had = autorun(); wchar_t v[2048] = L""; DWORD vs = sizeof v; RegGetValueW(HKEY_CURRENT_USER, RUN, L"DrawTime", RRF_RT_REG_SZ, 0, v, &vs); if (had) setAutorun(false);
      fixAutorun(); for (int st = ST_HELLO; st < ST_COUNT; st++) guideGo(st); ok("자동 실행: 안내를 끝까지 봐도 켜지 않으면 등록하지 않음", !autorun()); guideAct(G_AUTORUN); ok("자동 실행: 직접 켜면 등록", autorun()); guideAct(G_AUTORUN); ok("자동 실행: 다시 누르면 지움", !autorun());
      RegSetKeyValueW(HKEY_CURRENT_USER, RUN, L"DrawTime", REG_SZ, L"old", 8); fixAutorun(); wchar_t n[2048] = L""; DWORD ns = sizeof n; RegGetValueW(HKEY_CURRENT_USER, RUN, L"DrawTime", RRF_RT_REG_SZ, 0, n, &ns); ok("자동 실행: 켜 둔 PC에서 파일을 옮기면 경로만 고침", W(n) == L"\"" + exePath() + L"\""); setAutorun(false);
      if (had) RegSetKeyValueW(HKEY_CURRENT_USER, RUN, L"DrawTime", REG_SZ, v, (DWORD)(wcslen(v) + 1) * 2); }
    DestroyWindow(g_guide); g_guide = 0;
    // ---- 부분만 다시 그린 화면이 전체를 다시 그린 화면과 한 점도 다르지 않은지 ----
    { bool same = true; g_front = false; g_track = Tracker(); const float ks = g_scale; for (float sc : { 1.f, 1.25f, 1.5f, 2.f }) for (int v = 0; v < 4; v++) {
        g_scale = sc; g_max = v == 2; g_size = v == 0 ? baseSize() : v == 1 ? SIZE{ 760, 420 } : v == 2 ? SIZE{ 1600, 900 } : SIZE{ 431, 777 }; g_size = fitSize(g_size.cx, g_size.cy, false); layout();
        g_intro = g_chart = g_quoteT = g_roll = now() - 9000; g_penSeen = -100000; g_log.ms[g_day] = 134 * 60000 + 5000; g_hot = H_NONE; g_hotBar = -1; paint(true); dropCard();
        for (int i = 1; i <= 3; i++) { g_log.ms[g_day] += 7000; g_track.counting = i % 2; paint(false); } std::vector<BYTE> a((BYTE *)g_view->bits, (BYTE *)g_view->bits + (size_t)g_view->w * g_view->h * 4); paint(true); same &= !memcmp(a.data(), g_view->bits, a.size()); }
      g_track.counting = false; g_max = false; g_scale = ks; g_size = baseSize(); layout(); paint(true); ok("부분만 그린 화면이 전체를 그린 화면과 같음(배율 4가지, 크기 4가지)", same); }
    { static bool can = true; auto yes = +[]() { return can; }; int oi = g_input; g_input = IN_MOUSE; RAWMOUSE m{}; m.usButtonFlags = GetSystemMetrics(SM_SWAPBUTTON) ? RI_MOUSE_RIGHT_BUTTON_DOWN : RI_MOUSE_LEFT_BUTTON_DOWN; onMouse(m, yes); bool a = g_mouseDown; g_front = false; i64 t0 = now(); while (now() - t0 < 1300) { tick(); g_front = false; Sleep(20); }
      ok("누른 채 화면이 잠기면 1초 뒤 누름을 잊음", a && !g_mouseDown); g_guide = g_wnd; onMouse(m, yes); t0 = now(); while (now() - t0 < 1300) { i64 k = now(); if (g_mouseDown && k - t0 < 1300) { tick(); g_front = false; } Sleep(20); } ok("안내의 연습에서는 1초가 넘어도 누름을 유지", g_mouseDown); g_mouseDown = false; g_guide = 0; g_input = oi; }
    { g_setTab = 2; g_setY = 0; g_set = CreateWindowExW(0, L"T", L"", WS_POPUP, 0, 0, (int)(SW * g_scale), (int)(SH * g_scale), 0, 0, hi, 0); { Canvas k(SW, SH); drawSettings(*k.g, SH); } auto at = [](float y) { return MAKELPARAM((int)((SW - 5) * g_scale), (int)(y * g_scale)); };
      setProc(g_set, WM_LBUTTONDOWN, MK_LBUTTON, at(STOP + 10)); bool a = g_setDrag && g_setY < 1; setProc(g_set, WM_MOUSEMOVE, MK_LBUTTON, at(SH + 50)); bool b = g_setY == g_setMax && g_setMax > 100; setProc(g_set, WM_MOUSEMOVE, MK_LBUTTON, at(0)); bool c1 = g_setY == 0; setProc(g_set, WM_CAPTURECHANGED, 0, 0); ok("설정 창 스크롤바를 끌면 처음부터 끝까지 움직임", a && b && c1 && !g_setDrag); DestroyWindow(g_set); g_set = 0; g_setTab = 0; }
    // ---- 반복해서 그려도 자원이 늘지 않는지, 한 번 그리는 시간. Wine은 GetGuiResources를 지원하지 않아 만들기 실패로 확인한다 ----
    g_demo = false; g_log.ms[g_day] = 134 * 60000; g_miniPos = 0; g_front = true; paint(); stepMini(); auto mem = []() { PROCESS_MEMORY_COUNTERS m; m.cb = sizeof m; K32GetProcessMemoryInfo(GetCurrentProcess(), &m, sizeof m); return (long)(m.PagefileUsage / 1024); };
    for (int i = 0; i < 30; i++) paint();
    long m0 = mem(); i64 t = now(); for (int i = 0; i < 300; i++) paint(); double big = (now() - t) / 300.; t = now(); for (int i = 0; i < 300; i++) { g_log.ms[g_day] += 1000; stepMini(); } double mini = (now() - t) / 300.;
    { Canvas k(SW, SH); t = now(); for (int i = 0; i < 60; i++) { g_setTab = i % 3; drawSettings(*k.g, SH); } } double set = (now() - t) / 60.; long m1 = mem();
    int made = 0; for (; made < 70000; made++) { Canvas k(4, 4); if (!k.dc || !k.bm || !k.bits) break; }
    fprintf(out, "INFO 그리기 평균 ms: 큰 창 %.1f, 작은 시간 %.1f, 설정 %.1f. 메모리 %ldKB > %ldKB. 그림판 생성 %d회. GDI 개수 %lu(0이면 측정 불가)\n", big, mini, set, m0, m1, made, GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS));
    ok("660번 그려도 메모리가 1MB 넘게 늘지 않음", m0 > 0 && m1 - m0 < 1024); ok("GDI 객체 7만 번 만들고 지워도 고갈되지 않음", made == 70000);
    fprintf(out, "실패 %d\n", fails); fclose(out); return fails;
}
