// 첫 실행 안내(Onboarding): 태블릿 확인, 펜 연습, 그림 프로그램 확인을 한 단계씩 직접 해 보게 한다.
// 막히는 단계마다 도움말이 있고, 어느 단계도 사용을 막지 않는다. 테스트 결과 파일도 여기서 만든다.
#pragma once
enum { G_NEXT = 1, G_BACK, G_LATER, G_HELP, G_HELPBACK, G_FORCE, G_REPORT, G_ADDAPP, G_CAPTURE, G_MINI, G_CLOSEAPP, G_CLEAR, G_AUTORUN, G_INPUT = 40 };
enum { ST_UNZIP = -1, ST_HELLO, ST_INPUT, ST_TABLET, ST_PEN, ST_APP, ST_STREAM, ST_DONE, ST_COUNT };
const float GW = 480, GH = 640, GP = 32; const RectF PAD_BOX(GP, 236, GW - 2 * GP, 170);
const i64 NEED_MS = 3000;                  // 이만큼 그으면 통과
static int g_gStep, g_gHot, g_gFocus = -1; static bool g_gHelp, g_gInk; static std::vector<Spot> g_gSpots; static std::vector<std::vector<PointF>> g_ink;
static Tracker g_prac; static i64 g_pracMs, g_pracUp = -1, g_inkMs, g_inkT, g_appBase; static bool g_appSeen;

static bool fromZip() {                    // 압축을 풀지 않고 연 경우 Windows가 임시 폴더에 풀어 실행한다
    wchar_t t[MAX_PATH], l[MAX_PATH]; GetTempPathW(MAX_PATH, t); if (!GetLongPathNameW(t, l, MAX_PATH)) return false;
    return !_wcsnicmp(exePath().c_str(), l, wcslen(l));
}
static DWORD winBuild() {
    typedef LONG(WINAPI * F)(OSVERSIONINFOW *); F f = (F)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"); OSVERSIONINFOW v{}; v.dwOSVersionInfoSize = sizeof v; return f && !f(&v) ? v.dwBuildNumber : 0;
}
static bool canHide() {                     // 19041보다 낮으면 숨는 대신 검은 상자로 나온다. 그보다 높아도 이 앱 같은 반투명 창은 거절하는 Windows가 있어(Server 2022에서 오류 8) 보이지 않는 창으로 한 번 물어본다
    static int can = -1; if (can >= 0) return can; if (winBuild() < 19041) { can = 0; return false; }
    HWND h = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"DrawTimeToast", L"", WS_POPUP, 0, 0, 10, 10, 0, 0, g_inst, 0); if (!h) return false;
    can = SetWindowDisplayAffinity(h, 0x11) != 0; DestroyWindow(h); return can;
}
static const wchar_t *NO_HIDE = L"이 PC에서는 방송 화면에서 숨길 수 없습니다. 방송할 때는 작은 시간 창을 꺼 주세요.";
static bool applyCapture() {               // 방송이나 녹화 화면에서 이 앱의 창을 뺀다. 내 모니터에는 그대로 보인다
    static bool used; bool hide = getNum(L"hideCapture", 0), all = true; if (hide && !canHide()) return false; if (!hide && !used) return true; used = true;      // 켠 적이 없으면 Windows에 아무것도 요청하지 않는다
    for (HWND w : { g_wnd, g_toast, g_mini, g_miniX }) all &= SetWindowDisplayAffinity(w, hide ? 0x11 : 0) != 0;      // 0x11 WDA_EXCLUDEFROMCAPTURE
    return all;
}
static void toggleCapture(HWND owner) {
    bool on = !getNum(L"hideCapture", 0); setNum(L"hideCapture", on);
    if (on && !applyCapture()) { setNum(L"hideCapture", 0); applyCapture(); MessageBoxW(owner, NO_HIDE, L"Drawing_Time", MB_ICONINFORMATION); }
    else applyCapture();
}
static void addApp() { if (g_other.empty()) return; W a = getStr(L"apps"); setStr(L"apps", a.empty() ? g_other : a + L"|" + g_other); recheckFront(); }

// ---- 테스트 결과 파일: 사용자가 직접 만들고 직접 올린다. 그림, 창 제목, PC 이름, 사용자 이름은 넣지 않는다 ----
static std::string utf8(const W &w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), 0, 0, 0, 0); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, 0, 0); return s; }
static W reportText() {
    wchar_t b[256]; W s = L"Drawing_Time 테스트 결과\r\n이 파일에는 아래에 보이는 내용만 들어 있습니다. 그림, 화면, 창 제목, 이름은 없습니다.\r\n\r\n"; int y, m, d; civil(g_day, y, m, d);
    auto yes = [](DWORD v) { return v == 1 ? L"성공" : v == 2 ? L"안 됨" : L"아직"; };
    swprintf(b, 256, L"앱 버전: %ls%ls\r\n만든 날: %04d-%02d-%02d\r\nWindows 빌드: %lu\r\n화면 배율: %d%%, 모니터 %d대\r\n\r\n", APP_VERSION, g_demo ? L" (체험판)" : L"", y, m, d, winBuild(), (int)(g_scale * 100 + .5f), GetSystemMetrics(SM_CMONITORS)); s += b;
    swprintf(b, 256, L"[처음 안내 결과]\r\n그리는 도구: %ls\r\n태블릿 찾기: %ls\r\n펜으로 긋기: %ls\r\n그림 프로그램에서 긋기: %ls\r\n방송 화면에서 숨기기: %ls\r\n뗀 뒤 타이머가 계속 가는 시간: %d초\r\n\r\n", g_input == IN_PEN ? L"태블릿 펜" : g_input == IN_MOUSE ? L"마우스" : L"둘 다", yes(getNum(L"gTablet", 0)), yes(getNum(L"gPen", 0)), yes(getNum(L"gApp", 0)), getNum(L"hideCapture", 0) ? L"켬" : L"끔", idleNow()); s += b;
    s += L"[태블릿 신호] 앱을 켠 뒤 지금까지\r\n"; int n = 0;
    UINT c = 0; GetRawInputDeviceList(0, &c, sizeof(RAWINPUTDEVICELIST)); c += 8; std::vector<RAWINPUTDEVICELIST> l(c); UINT got = GetRawInputDeviceList(l.data(), &c, sizeof l[0]);
    for (UINT i = 0; got != (UINT)-1 && i < got; i++) {
        RID_DEVICE_INFO r; if (!info(l[i].hDevice, r) || r.dwType != RIM_TYPEHID || (r.hid.usUsagePage != 0x0D && r.hid.usUsagePage < 0xFF00)) continue;
        const Dev *v = 0; for (auto &e : g_devs) if (e.h == l[i].hDevice) v = &e;
        swprintf(b, 256, L"장치 %04lX:%04lX, 종류 %04X:%04X, %ls", r.hid.dwVendorId, r.hid.dwProductId, r.hid.usUsagePage, r.hid.usUsage, penKind(r) ? L"펜으로 봄" : L"펜으로 보지 않음"); s += b; n++;
        if (v && v->reports) { swprintf(b, 256, L", 신호 %lld번, 그중 닿음 %lld번, 형식 %02X %02X 길이 %lu, 판정 %ls", (long long)v->reports, (long long)v->hits, v->id[0], v->id[1], v->len, v->tip ? L"표준" : v->exact ? L"와콤 전용" : L"움직임"); s += b; }
        s += L"\r\n";
    }
    if (!n) s += L"태블릿으로 보이는 장치가 없습니다.\r\n";
    swprintf(b, 256, L"절대 좌표 마우스 신호: %lld번\r\n마우스 버튼 누름: %lld번, 그중 그리기로 봄 %lld번\r\n\r\n", (long long)g_absMouse, (long long)g_presses, (long long)g_strokes); s += b;
    W apps = getStr(L"apps"); s += L"[그림 프로그램]\r\n마지막으로 알아본 것: " + (g_frontName.empty() ? W(L"없음") : g_frontName) + L"\r\n직접 추가한 것: " + (apps.empty() ? W(L"없음") : apps) + L"\r\n\r\n[그린 시간]\r\n";
    for (int k = 13; k >= 0; k--) if (g_log.day(g_day - k)) { civil(g_day - k, y, m, d); swprintf(b, 256, L"%04d-%02d-%02d  %ls\r\n", y, m, d, hm(g_log.day(g_day - k)).c_str()); s += b; }
    return s + L"\r\n[하고 싶은 말] 아래에 자유롭게 적어 주세요.\r\n\r\n";
}
static bool writeReport(const W &path) {
    std::string s = "\xEF\xBB\xBF" + utf8(reportText()); DWORD n = 0; HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (f == INVALID_HANDLE_VALUE) return false;
    bool ok = WriteFile(f, s.data(), (DWORD)s.size(), &n, 0) && n == s.size(); CloseHandle(f); return ok;
}
static bool copyMail() {
    const wchar_t a[] = DEV_MAIL; HGLOBAL m = GlobalAlloc(GMEM_MOVEABLE, sizeof a); if (!m) return false; memcpy(GlobalLock(m), a, sizeof a); GlobalUnlock(m);
    if (!OpenClipboard(g_wnd)) { GlobalFree(m); return false; }
    EmptyClipboard(); bool ok = SetClipboardData(CF_UNICODETEXT, m); CloseClipboard(); if (!ok) GlobalFree(m); return ok;
}
static void sendMail(HWND owner) {         // 새 메일 창만 연다. 제목은 "Drawing_Time v16 의견"
    if (openQuiet(L"mailto:" DEV_MAIL L"?subject=Drawing_Time%20" APP_VERSION L"%20%EC%9D%98%EA%B2%AC")) return;
    bool ok = copyMail(); MessageBoxW(owner, ok ? L"메일 프로그램을 열지 못해 주소를 대신 복사했습니다. 쓰시는 메일에서 받는 사람 칸에 붙여 넣어 주세요.\n\n" DEV_MAIL : L"메일 프로그램을 열지 못했습니다. 쓰시는 메일에서 이 주소로 보내 주세요.\n\n" DEV_MAIL, L"Drawing_Time", MB_ICONINFORMATION);
}
static void makeReport(HWND owner) {
    wchar_t p[MAX_PATH] = L"", win[MAX_PATH] = L"", b[64]; SHGetFolderPathW(0, CSIDL_DESKTOPDIRECTORY, 0, 0, p); SYSTEMTIME t; GetLocalTime(&t);
    swprintf(b, 64, L"\\Drawing_Time_Report_%04d%02d%02d_%02d%02d%02d.txt", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond); W path = W(p) + b;
    if (!*p || !writeReport(path)) { MessageBoxW(owner, L"바탕화면에 파일을 만들지 못했습니다. 이 화면을 찍어 메일로 보내 주세요.\n" DEV_MAIL, L"Drawing_Time", MB_ICONWARNING); return; }
    MessageBoxW(owner, (L"바탕화면에 파일을 만들었습니다.\n\n" + W(b + 1) + L"\n\n문제를 알리려면 파일을 열어 내용을 확인한 뒤 메일에 붙여 보내 주세요.\n" DEV_MAIL L"\n\n자동으로 보내지지는 않습니다.").c_str(), L"Drawing_Time", MB_ICONINFORMATION);
    GetWindowsDirectoryW(win, MAX_PATH); ShellExecuteW(0, L"open", (W(win) + L"\\explorer.exe").c_str(), (L"/select,\"" + path + L"\"").c_str(), 0, SW_SHOWNORMAL);
}

// ---- 진행 상태 ----
static W idleText() { return std::to_wstring(idleNow()) + L"초"; }
static i64 appGain() { return (g_log.day(g_day) - g_appBase) / (g_demo ? DEMO_SPEED : 1); }
static bool penDone() { return g_pracMs >= NEED_MS; }
static bool liftDone() { return penDone() && g_prac.down.empty() && g_pracUp >= 0 && now() - g_pracUp >= 1000; }
static bool g_liftOk;                      // 한 번 확인되면 다시 그어도 유지한다
static bool stepOk() {
    switch (g_gStep) { case ST_TABLET: return mouseOn() || g_tablet; case ST_PEN: return g_liftOk; case ST_APP: return appGain() >= NEED_MS; }
    return true;
}
static void guideContact(const void *who, bool on, i64 t) {
    if (!g_guide || g_gStep != ST_PEN || g_gHelp) return;
    g_pracMs += g_prac.contact(who, on, t, true);
    if (!g_prac.down.empty()) g_pracUp = -1; else if (g_pracUp < 0) g_pracUp = t;
}
static void guideTick() {
    if (!g_guide) return;
    i64 t = now();
    if (g_gStep == ST_PEN && !g_gHelp) {
        g_pracMs += g_prac.advance(t, true); if (!g_prac.down.empty()) g_pracUp = -1; else if (g_pracUp < 0) g_pracUp = t;
        if (g_gInk) { g_inkMs += min((i64)200, t - g_inkT); } g_inkT = t; if (liftDone()) g_liftOk = true;
    }
    if (g_gStep == ST_APP) g_appSeen |= g_front;
    static bool was; static int wasStep = -9; bool ok = stepOk(); if (ok && (!was || wasStep != g_gStep)) { if (g_gStep == ST_TABLET && g_tablet) setNum(L"gTablet", 1); if (g_gStep == ST_PEN) setNum(L"gPen", 1); if (g_gStep == ST_APP) setNum(L"gApp", 1); }
    was = ok; wasStep = g_gStep;
    // 바뀐 것이 있을 때만 다시 그린다
    static W sig; W s = std::to_wstring(g_gStep) + (ok ? L"o" : L"x") + std::to_wstring(g_pracMs / 100) + (g_prac.down.empty() ? L"u" : L"d") + std::to_wstring(appGain() / 100) + (g_front ? L"f" : L"-") + (g_tablet ? L"t" : L"-") + (g_inkMs > 2000 ? L"i" : L"-") + g_other;
    if (s != sig) { sig = s; InvalidateRect(g_guide, 0, FALSE); }
}

// ---- 그리기 ----
static float para(Graphics &g, const W &s, float y, FontFamily *f = 0, float px = 15, Color c = Color(255, 78, 89, 104), float x = GP, float w = GW - 2 * GP) {
    for (auto &l : wrap(g, s, f ? f : g_med, px, w)) { text(g, l, f ? f : g_med, px, x, y, c); y += px * 1.6f; } return y;
}
static float item(Graphics &g, int n, const W &s, float y) {        // 번호가 붙은 할 일
    box(g, GP, y, 26, 26, 13, PALE); text(g, std::to_wstring(n), g_bold, 14, GP + 13, y + 4, BLUE, 1); return max(para(g, s, y + 2, 0, 15, INK, GP + 38, GW - 2 * GP - 38), y + 28) + 10;
}
static float check(Graphics &g, bool on, const W &s, float y) {
    box(g, GP, y, 24, 24, 12, on ? BLUE : Color(255, 229, 232, 235)); Pen p(Color(255, 255, 255, 255), 2.4f); p.SetStartCap(LineCapRound); p.SetEndCap(LineCapRound); p.SetLineJoin(LineJoinRound);
    PointF v[3] = { PointF(GP + 7, y + 12.5f), PointF(GP + 10.8f, y + 16.2f), PointF(GP + 17, y + 8.5f) }; g.DrawLines(&p, v, 3); return max(para(g, s, y + 1, 0, 15, on ? INK : SUB, GP + 36, GW - 2 * GP - 36), y + 26) + 8;
}
static void button(Graphics &g, float x, float y, float w, float h, const W &s, int id, int kind) {      // kind 0 회색, 1 파랑, 2 못 누름
    bool hot = g_gHot == id; box(g, x, y, w, h, 14, kind == 1 ? hot ? Color(255, 18, 76, 176) : BLUE : hot && !kind ? Color(255, 229, 232, 235) : LINE);
    text(g, s, g_bold, 15, x + w / 2, y + (h - 21) / 2, kind == 1 ? Color(255, 255, 255, 255) : kind ? Color(255, 176, 184, 193) : Color(255, 78, 89, 104), 1); if (kind < 2) g_gSpots.push_back({ RectF(x, y, w, h), id });
}
static float gToggle(Graphics &g, float y, const W &t, const W &d, int id, bool on) {
    text(g, t, g_bold, 15, GP, y, INK); drawToggle(g, GW - GP - 44, y, on); g_gSpots.push_back({ RectF(GP - 8, y - 8, GW - 2 * GP + 16, 38), id }); return para(g, d, y + 28, 0, 13, SUB) + 16;
}
static void drawHelp(Graphics &g) {
    float y = 72; text(g, L"괜찮아요, 하나씩 볼게요", g_bold, 24, GP, y, INK); y += 52; int n = 1;
    if (g_gStep == ST_TABLET) {
        y = item(g, n++, L"태블릿의 USB 선을 뺐다가 다시 꽂아 주세요. 무선이라면 태블릿 전원을 켜 주세요.", y);
        y = item(g, n++, L"태블릿에 펜을 대고 움직여 보세요. 화면의 화살표가 따라 움직이지 않으면 태블릿 회사(와콤, 휴이온 등)의 드라이버가 설치되어 있는지 확인해 주세요.", y);
        y = item(g, n++, L"화살표가 잘 움직이는데도 못 찾는다면 이 앱이 아직 모르는 태블릿일 수 있어요. 고장이 아니에요. 아래 버튼으로 파일을 만들면 알릴 곳도 나와요.", y);
    } else if (g_gStep == ST_PEN && mouseOn()) {
        y = item(g, n++, L"네모 안에서 마우스 왼쪽 버튼을 누른 채로 움직여 주세요. 누르기만 하고 움직이지 않으면 오르지 않아요.", y);
        y = item(g, n++, L"3초 넘게 그은 다음에는 버튼에서 손을 떼고 잠깐 기다려 주세요.", y);
        if (g_input == IN_BOTH) y = item(g, n++, L"펜으로 안 되면 마우스로도 해 보세요. 마우스는 되고 펜만 안 되면 아래 버튼으로 파일을 만들면 알릴 곳도 나와요.", y);
        else y = item(g, n++, L"그래도 안 되면 아래 버튼으로 파일을 만들면 알릴 곳도 나와요.", y);
    } else if (g_gStep == ST_PEN) {
        y = item(g, n++, L"태블릿 펜으로 그어 주세요. 마우스로 그리신다면 [돌아가서 다시 하기] 뒤에 [이전]을 눌러 도구를 [마우스]로 바꿔 주세요.", y);
        y = item(g, n++, L"펜을 움직여도 화면의 화살표가 가만히 있다면 태블릿 선을 뺐다가 다시 꽂아 주세요.", y);
        y = item(g, n++, L"떼어도 시간이 계속 오르면 펜을 태블릿에서 한 뼘쯤 멀리 떼 보세요. 그러면 멈추는 태블릿도 있어요.", y);
        y = item(g, n++, L"그래도 안 되면 이 앱이 아직 모르는 펜 신호예요. 고장이 아니에요. 아래 버튼으로 파일을 만들면 알릴 곳도 나와요.", y);
    } else {
        y = item(g, n++, L"그림 프로그램 화면을 한 번 눌러 맨 앞으로 가져온 뒤, 캔버스에 그어 주세요.", y);
        y = item(g, n++, L"이 창에 \"그림 그리는 프로그램이 맞나요?\"가 나오면 이름을 확인하고 [네, 맞아요]를 눌러 주세요.", y);
        y = item(g, n++, L"그림 프로그램을 \"관리자 권한으로 실행\"했다면 신호를 받지 못할 수 있어요. 그림을 저장하고 닫은 뒤 평소처럼 두 번 눌러 켜 주세요.", y);
        y = item(g, n++, L"그래도 안 되면 아래 버튼으로 파일을 만들면 알릴 곳도 나와요.", y);
    }
    button(g, GP, GH - 146, GW - 2 * GP, 48, L"테스트 결과 파일 만들기", G_REPORT, 0); float w = (GW - 2 * GP - 10) / 2;
    button(g, GP, GH - 86, w, 52, L"돌아가서 다시 하기", G_HELPBACK, 1); button(g, GP + w + 10, GH - 86, w, 52, L"일단 넘어가기", G_FORCE, 0);
}
static void drawGuide(Graphics &g) {
    g.Clear(Color(255, 255, 255, 255)); g_gSpots.clear(); wchar_t b[64]; bool ok = stepOk(); const bool mo = g_demo || g_input == IN_MOUSE, bo = !g_demo && g_input == IN_BOTH; float y = 72; const Color TX(255, 78, 89, 104);
    if (g_gStep >= 0) for (int i = 0; i < ST_COUNT; i++) box(g, GP + i * 30.f, 34, 24, 5, 2.5f, i <= g_gStep ? BLUE : Color(255, 229, 232, 235));
    if (g_gStep >= 0 && g_gStep < ST_DONE) { float w = textW(g, L"나중에 하기", g_med, 13); text(g, L"나중에 하기", g_med, 13, GW - GP - w, 27, g_gHot == G_LATER ? INK : SUB); g_gSpots.push_back({ RectF(GW - GP - w - 8, 20, w + 16, 32), G_LATER }); }
    if (g_gHelp) { drawHelp(g); goto focus; }
    {
    const wchar_t *next = L"다음"; bool help = false;
    if (g_gStep == ST_UNZIP) {
        text(g, L"압축을 먼저 풀어 주세요", g_bold, 24, GP, y, INK); y = para(g, L"지금은 압축 파일 안에서 바로 열린 상태예요. 이대로 쓰면 다음에 켤 때 앱이 사라질 수 있어요.", y + 46) + 18;
        y = item(g, 1, L"아래 [앱 닫기]를 눌러 주세요.", y); y = item(g, 2, L"받은 압축 파일(ZIP)을 오른쪽 클릭하고 [압축 풀기]를 눌러 주세요.", y); y = item(g, 3, L"새 창이 뜨면 그 창의 [압축 풀기]를 한 번 더 눌러 주세요.", y);
        y = item(g, 4, L"새로 생긴 폴더를 열고 Drawing_Time을 두 번 눌러 주세요.", y); button(g, GP, GH - 146, GW - 2 * GP, 48, L"그냥 한번 써 보기", G_FORCE, 0); button(g, GP, GH - 86, GW - 2 * GP, 52, L"앱 닫기", G_CLOSEAPP, 1); goto focus;
    }
    if (g_gStep == ST_HELLO) {
        text(g, L"반가워요!", g_bold, 28, GP, y, INK); y = para(g, L"Drawing_Time은 진짜 그린 시간만 재서 보여 주는 앱이에요.", y + 54, 0, 17, INK) + 6;
        y = para(g, L"2분이면 준비가 끝나요. 화면에 나오는 대로 하나씩만 따라 해 주세요.", y) + 22;
        y = check(g, true, L"시작 버튼도, 정지 버튼도 없어요. 그으면 오르고, 손을 놓으면 알아서 멈춰요.", y); y = check(g, true, L"그림, 화면, 키보드 입력은 기록하지 않아요.", y); y = check(g, true, L"기록은 이 PC에만 남고, 어디에도 보내지 않아요.", y);
        if (g_demo) para(g, L"지금은 체험판이라 펜 대신 마우스로 해 볼 수 있어요.", y + 10, 0, 13, BLUE);
        next = L"시작하기";
    } else if (g_gStep == ST_INPUT) {
        text(g, L"무엇으로 그리세요?", g_bold, 24, GP, y, INK); y = para(g, L"고른 도구로 그은 시간만 세요. 나중에 설정에서 바꿀 수 있어요.", y + 46) + 20;
        static const wchar_t *N[] = { L"태블릿 펜", L"마우스", L"둘 다" }, *D[] = { L"와콤, 휴이온, XP-Pen 같은 태블릿으로 그려요.", L"태블릿 없이 마우스로 그려요.", L"펜과 마우스를 번갈아 써요." };
        for (int i = 0; i < 3; i++) {
            bool sel = i == g_input; box(g, GP, y, GW - 2 * GP, 78, 16, sel ? BLUE : g_gHot == G_INPUT + i ? Color(255, 229, 232, 235) : LINE); if (sel) box(g, GP + 2, y + 2, GW - 2 * GP - 4, 74, 14, PALE);
            text(g, N[i], g_bold, 17, GP + 20, y + 16, sel ? BLUE : INK); text(g, D[i], g_med, 13, GP + 20, y + 43, TX); g_gSpots.push_back({ RectF(GP, y, GW - 2 * GP, 78), G_INPUT + i }); y += 90;
        }
    } else if (g_gStep == ST_TABLET) {
        text(g, L"태블릿을 연결해 주세요", g_bold, 24, GP, y, INK); y = para(g, !g_demo && g_input == IN_BOTH ? L"태블릿을 평소처럼 PC에 연결해 주세요. 지금 없다면 그냥 [다음]을 눌러 마우스로 먼저 해도 돼요." : L"그림 그릴 때 쓰는 태블릿을 평소처럼 PC에 연결해 주세요. 연결하면 이 화면이 알아서 바뀌어요.", y + 46) + 30;
        bool tab = g_demo || g_tablet; box(g, GP, y, GW - 2 * GP, 130, 20, tab ? PALE : LINE); drawTabletIcon(g, GW / 2, y + 44, tab ? BLUE : Color(255, 176, 184, 193));
        text(g, g_demo ? L"체험판은 태블릿 없이도 돼요" : tab ? L"태블릿을 찾았어요!" : L"태블릿을 기다리고 있어요", g_bold, 17, GW / 2, y + 88, tab ? BLUE : SUB, 1); help = !ok;
    } else if (g_gStep == ST_PEN) {
        text(g, bo ? L"펜이나 마우스로 그어 보세요" : mo ? L"마우스로 그어 보세요" : L"펜으로 그어 보세요", g_bold, 24, GP, y, INK);
        y = para(g, bo ? L"아래 네모 안에 펜으로, 또는 마우스 왼쪽 버튼을 누른 채 3초쯤 쓱쓱 그은 다음, 떼 보세요." : mo ? L"아래 네모 안에서 마우스 왼쪽 버튼을 누른 채 3초쯤 쓱쓱 그은 다음, 손을 떼 보세요." : L"아래 네모 안에 태블릿 펜으로 3초쯤 쓱쓱 그은 다음, 펜을 떼 보세요. 잘 그릴 필요 없어요.", y + 46);
        bool on = !g_prac.down.empty(); swprintf(b, 64, L"%.1f초", g_pracMs / 1000.); text(g, b, g_bold, 24, GP, 192, RED); text(g, on ? L"작업중..." : L"멈춤", g_med, 14, GP + textW(g, b, g_bold, 24) + 12, 201, on ? RED : SUB);
        box(g, PAD_BOX.X, PAD_BOX.Y, PAD_BOX.Width, PAD_BOX.Height, 16, LINE); if (g_ink.empty()) text(g, L"여기에 그어 주세요", g_med, 15, GW / 2, PAD_BOX.Y + 74, Color(255, 176, 184, 193), 1);
        Pen p(INK, 3); p.SetStartCap(LineCapRound); p.SetEndCap(LineCapRound); p.SetLineJoin(LineJoinRound); g.SetClip(PAD_BOX); for (auto &s : g_ink) if (s.size() > 1) g.DrawLines(&p, s.data(), (INT)s.size()); g.ResetClip();
        y = PAD_BOX.Y + PAD_BOX.Height + 18; y = check(g, penDone(), penDone() ? L"그으니까 시간이 올랐어요" : L"3초 넘게 긋기", y); y = check(g, g_liftOk, g_liftOk ? idleNow() ? L"떼니까 멈췄어요. 실제로 그릴 때는 생각할 시간을 위해 " + idleText() + L" 더 세고 멈춰요. 설정에서 바꿀 수 있어요." : W(L"떼니까 바로 멈췄어요") : L"떼고 1초 기다리기", y);
        if (!mouseOn() && !penDone() && g_inkMs > 2000) para(g, L"선은 그려지는데 펜 신호가 오지 않아요. 마우스로 그리신다면 [이전]을 눌러 도구를 바꿔 주세요. 펜이 맞다면 [잘 안 돼요]를 눌러 주세요.", y, 0, 13, RED);
        help = !ok;
    } else if (g_gStep == ST_APP) {
        text(g, L"이제 진짜 그림 프로그램에서!", g_bold, 24, GP, y, INK); y = para(g, g_demo ? L"그림판을 열어 두었어요. 그림판에서 마우스를 누른 채 3초쯤 그어 보세요. 이 창은 닫지 말고 그대로 두세요." : g_input != IN_PEN ? L"평소 쓰는 그림 프로그램을 켜고, 캔버스에 3초쯤 그어 보세요. 마우스는 누른 채 움직여야 해요. 이 창은 닫지 말고 그대로 두세요." : L"평소 쓰는 그림 프로그램을 켜고, 캔버스에 펜으로 3초쯤 그어 보세요. 이 창은 닫지 말고 그대로 두세요.", y + 46) + 16;
        i64 gain = max((i64)0, appGain()); y = check(g, g_appSeen || ok, g_appSeen || ok ? L"그림 프로그램을 알아봤어요" : L"그림 프로그램을 켜서 앞으로 가져오기", y); y = check(g, ok, ok ? L"그림 프로그램에서도 시간이 올라요" : L"캔버스에 3초 넘게 긋기", y) + 6;
        box(g, GP, y, GW - 2 * GP, 76, 16, g_track.counting ? PALE : LINE); swprintf(b, 64, L"%.1f초", gain / 1000.); text(g, b, g_bold, 24, GP + 20, y + 23, RED); text(g, g_track.counting ? L"작업중..." : ok ? L"잘 돼요!" : g_front ? L"캔버스에 그어 주세요" : g_appSeen ? L"그림 프로그램을 눌러 주세요" : L"그림 프로그램을 기다려요", g_med, 14, GW - GP - 20, y + 29, SUB, 2); y += 92;
        if (!ok && !g_front && !g_other.empty() && !g_appSeen) {
            box(g, GP, y, GW - 2 * GP, 104, 16, Color(255, 255, 247, 230)); y = para(g, L"방금 쓰신 프로그램: " + g_other, y + 12, g_bold, 14, INK, GP + 16, GW - 2 * GP - 32); para(g, L"그림 그리는 프로그램이 맞나요?", y, 0, 13, TX, GP + 16); button(g, GW - GP - 126, y + 20, 110, 38, L"네, 맞아요", G_ADDAPP, 1);
        }
        help = !ok;
    } else if (g_gStep == ST_STREAM) {
        text(g, L"작은 시간 창이 떠요", g_bold, 24, GP, y, INK); y = para(g, L"그림을 그리는 동안 화면 맨 위에 이런 창이 떠요. 오늘 그린 시간이에요. 그림 그리는 데 방해되지 않게 클릭이 그대로 통과해요. 자물쇠를 누르면 원하는 곳으로 끌어 옮길 수 있고, 다시 누르면 고정돼요.", y + 46) + 14;
        box(g, GP, y, GW - 2 * GP, 74, 16, Color(255, 214, 220, 227)); { float w = miniW(g, 4354000); GraphicsState st = g.Save(); g.TranslateTransform((GW - w) / 2, y + 20); bool c = g_track.counting; g_track.counting = true; drawMini(g, 4354000, w); g_track.counting = c; g.TranslateTransform(w + 1 - BW - 2, 1); drawButtons(g); g.Restore(st); } y += 98;
        y = gToggle(g, y, L"그릴 때 작은 시간 표시", L"창 오른쪽의 X를 눌러도 꺼져요. 꺼도 시간은 계속 재요.", G_MINI, g_miniPos < 5);
        gToggle(g, y, L"방송 화면에서 숨기기", canHide() ? L"방송을 하신다면 켜 주세요. 내 화면에는 보이고 OBS 같은 방송 화면에는 나오지 않게 해요. 방송 전에 OBS 미리보기로 꼭 한 번 확인해 주세요." : L"이 Windows 버전에서는 쓸 수 없어요. 방송할 때는 위의 작은 시간 표시를 꺼 주세요.", G_CAPTURE, getNum(L"hideCapture", 0) != 0);
    } else {
        text(g, L"준비가 끝났어요!", g_bold, 28, GP, y, INK); y = para(g, g_demo ? L"이제 평소처럼 그림만 그리시면 돼요." : L"마지막으로 하나만 골라 주세요.", y + 54, 0, 17, INK) + 14;
        if (!g_demo) y = gToggle(g, y, L"PC를 켜면 자동으로 띄우기", fromZip() ? L"압축을 푼 뒤 다시 열면 켤 수 있어요." : L"켜 두면 매번 찾아서 열지 않아도 돼요. 꺼 두면 직접 열 때만 재요. 나중에 설정에서 바꿀 수 있어요.", G_AUTORUN, autorun());
        y = check(g, true, L"큰 창이 안 보이면 화면 맨 아래 작업 표시줄에서 빨간 스톱워치 아이콘을 눌러 주세요.", y); y = check(g, true, L"20분 그릴 때마다 \"목표 달성!\"이 떠요.", y);
        y = check(g, true, L"설정은 큰 창의 톱니바퀴예요. 이 안내도 거기서 다시 볼 수 있어요.", y) + 8; box(g, GP, y, GW - 2 * GP, 92, 16, PALE); y = para(g, L"문제가 있으면 알려 주세요", y + 12, g_bold, 14, BLUE, GP + 16);
        para(g, L"톱니바퀴 > [테스트 결과 파일 만들기]를 누르면 바탕화면에 파일이 생기고, 보낼 메일 주소가 나와요.", y, 0, 13, INK, GP + 16, GW - 2 * GP - 32); next = L"끝내기";
    }
    float bw = GW - 2 * GP, bx = GP; if (g_gStep > ST_HELLO) { button(g, GP, GH - 86, 92, 52, L"이전", G_BACK, 0); bx += 102; bw -= 102; }
    if (help) button(g, bx, GH - 86, bw, 52, L"잘 안 돼요", G_HELP, 0); else button(g, bx, GH - 86, bw, 52, next, G_NEXT, 1);
    }
focus:
    if (g_gFocus >= 0 && g_gFocus < (int)g_gSpots.size()) { RectF r = g_gSpots[g_gFocus].r; GraphicsPath p; rrect(p, r.X - 3, r.Y - 3, r.Width + 6, r.Height + 6, 16); Pen pen(BLUE, 1.6f); g.DrawPath(&pen, &p); }
}

// ---- 창 ----
static void openPaint();
static void guidePlace() {                 // 그림 프로그램 단계에서는 오른쪽 아래로 비켜 맨 위에 남고, 나머지는 가운데
    MONITORINFO m; m.cbSize = sizeof m; GetMonitorInfoW(MonitorFromWindow(g_guide, MONITOR_DEFAULTTOPRIMARY), &m); RECT r; GetWindowRect(g_guide, &r); int w = r.right - r.left, h = r.bottom - r.top; bool side = g_gStep == ST_APP;
    SetWindowPos(g_guide, side ? HWND_TOPMOST : HWND_NOTOPMOST, side ? m.rcWork.right - w - 16 : (m.rcWork.left + m.rcWork.right - w) / 2, side ? m.rcWork.bottom - h - 16 : max(m.rcWork.top, (m.rcWork.top + m.rcWork.bottom - h) / 2), 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
}
static void guideGo(int step) {
    int old = g_gStep; g_gStep = step; g_gHelp = g_gInk = false; g_gFocus = -1;
    if (step == ST_PEN) { g_prac = Tracker(); g_pracMs = g_inkMs = 0; g_pracUp = -1; g_liftOk = false; g_ink.clear(); }
    if (step == ST_APP) { g_appBase = g_log.day(g_day); g_appSeen = false; if (g_demo && old != step) openPaint(); }
    if (g_guide && (old == ST_APP) != (step == ST_APP)) guidePlace();
}
static int nextStep(int step, int dir) {   // 해당 없는 단계는 건너뛴다
    do step += dir; while ((step == ST_INPUT && g_demo) || (step == ST_TABLET && !penOn())); return step;
}
static void guideAct(int id) {
    if (id >= G_INPUT && id < G_INPUT + 3) { setInput(id - G_INPUT); return; }
    switch (id) {
    case G_NEXT: if (g_gStep >= ST_DONE) { setNum(L"guideDone", 1); DestroyWindow(g_guide); raise(); } else guideGo(nextStep(g_gStep, 1)); break;
    case G_FORCE: if (g_gStep == ST_TABLET) setNum(L"gTablet", 2); if (g_gStep == ST_PEN) setNum(L"gPen", 2); if (g_gStep == ST_APP) setNum(L"gApp", 2); guideGo(nextStep(g_gStep, 1)); break;
    case G_BACK: guideGo(nextStep(g_gStep, -1)); break;
    case G_LATER: DestroyWindow(g_guide); break;
    case G_HELP: g_gHelp = true; g_gFocus = -1; break;
    case G_HELPBACK: guideGo(g_gStep); break;
    case G_REPORT: makeReport(g_guide); break;
    case G_ADDAPP: addApp(); break;
    case G_CAPTURE: if (canHide()) toggleCapture(g_guide); break;
    case G_MINI: setMini(g_miniPos < 5 ? 5 : (int)min((DWORD)4, getNum(L"miniLast", 0))); break;
    case G_AUTORUN: if (!fromZip()) toggleAutorun(g_guide); break;
    case G_CLOSEAPP: DestroyWindow(g_wnd); break;
    }
}
static int gSpotAt(LPARAM l) { for (auto &s : g_gSpots) if (s.r.Contains(GET_X_LPARAM(l) / g_gScale, GET_Y_LPARAM(l) / g_gScale)) return s.id; return 0; }
static LRESULT CALLBACK guideProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    PointF at(GET_X_LPARAM(l) / g_gScale, GET_Y_LPARAM(l) / g_gScale); trackShift(m, w);
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); { float keep = g_scale; g_scale = g_gScale; Canvas c(GW, GH); drawGuide(*c.g); c.g->Flush(FlushIntentionSync); BitBlt(dc, 0, 0, c.w, c.h, c.dc, 0, 0, SRCCOPY); g_scale = keep; } EndPaint(h, &ps); return 0; }
    case WM_LBUTTONDOWN: {
        g_gFocus = -1; if (g_gStep == ST_PEN && !g_gHelp && PAD_BOX.Contains(at)) { g_gInk = true; g_inkT = now(); if (g_ink.size() > 60) g_ink.erase(g_ink.begin()); g_ink.push_back({ at }); SetCapture(h); return 0; }
        int id = gSpotAt(l); if (id) { guideAct(id); if (g_guide) InvalidateRect(h, 0, FALSE); } return 0; }
    case WM_MOUSEMOVE: {
        if (g_gInk) { if (g_ink.back().size() < 4000) g_ink.back().push_back(at); InvalidateRect(h, 0, FALSE); return 0; }
        int k = gSpotAt(l); SetCursor(LoadCursor(0, k ? IDC_HAND : g_gStep == ST_PEN && !g_gHelp && PAD_BOX.Contains(at) ? IDC_CROSS : IDC_ARROW)); if (k != g_gHot) { g_gHot = k; InvalidateRect(h, 0, FALSE); }
        TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); return 0; }
    case WM_MOUSELEAVE: g_gHot = 0; InvalidateRect(h, 0, FALSE); return 0;
    case WM_LBUTTONUP: if (g_gInk) ReleaseCapture(); return 0;
    case WM_CAPTURECHANGED: g_gInk = false; return 0;
    case WM_KEYDOWN: {
        int n = (int)g_gSpots.size(); if (w == VK_TAB && n) g_gFocus = g_shift ? (g_gFocus <= 0 ? n - 1 : g_gFocus - 1) : (g_gFocus + 1) % n;
        else if ((w == VK_SPACE || w == VK_RETURN) && g_gFocus >= 0 && g_gFocus < n) guideAct(g_gSpots[g_gFocus].id);
        if (g_guide) InvalidateRect(h, 0, FALSE);
        return 0; }
    case WM_DESTROY: g_guide = 0; g_gHot = 0; g_gFocus = -1; g_gHelp = g_gInk = false; return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void openGuide(int step = ST_HELLO) {
    if (g_guide) { ShowWindow(g_guide, SW_RESTORE); SetForegroundWindow(g_guide); return; }
    const DWORD st = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX; MONITORINFO m; m.cbSize = sizeof m; GetMonitorInfoW(MonitorFromWindow(g_wnd, MONITOR_DEFAULTTOPRIMARY), &m);
    RECT f = { 0, 0, 0, 0 }; AdjustWindowRect(&f, st, FALSE); float room = (float)(m.rcWork.bottom - m.rcWork.top - (f.bottom - f.top) - 8); g_gScale = min(g_scale, room / GH);     // 화면이 작으면 버튼이 잘리지 않게 줄인다
    RECT r = { 0, 0, (LONG)(GW * g_gScale), (LONG)(GH * g_gScale) }; AdjustWindowRect(&r, st, FALSE); g_gStep = step; guideGo(step);
    g_guide = CreateWindowExW(0, L"DrawTimeGuide", L"Drawing_Time 사용법", st, m.rcWork.left, m.rcWork.top, r.right - r.left, r.bottom - r.top, 0, 0, g_inst, 0);
    if (g_guide) { guidePlace(); ShowWindow(g_guide, SW_SHOW); SetForegroundWindow(g_guide); }
}
