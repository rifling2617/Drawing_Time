// 설정 창: 설정, 앱 정보, 개발 기록. main.cpp의 그리기 도구와 설정 함수를 쓴다.
#pragma once
#include "about.h"
enum { S_TAB = 1, S_TASKBAR = 10, S_AUTORUN, S_MINI, S_CLEARAPPS, S_CAPTURE, S_GUIDE, S_REPORT, S_MOVE, S_INPUT = 30, S_IDLE = 40 };
struct Spot { RectF r; int id; };
static int g_setTab, g_setHot, g_setFocus = -1; static float g_setY, g_setMax; static std::vector<Spot> g_spots;
const float SW = 440, SH = 664, SP = 24, STOP = 64;           // 창 크기, 여백, 탭 높이

static bool canHide(); static void toggleCapture(HWND owner); static void openGuide(int step); static void makeReport(HWND owner);
static void setMini(int pos) {                 // 끌 때 쓰던 위치를 기억해 두었다가 다시 켤 때 쓴다
    if (pos == 5) setUnlock(false);
    if (pos == 5 && g_miniPos != 5) setNum(L"miniLast", g_miniPos);
    g_miniPos = pos; setNum(L"mini", pos);
}
static void toggleAutorun(HWND owner) { if (!setAutorun(!autorun())) MessageBoxW(owner, L"자동 실행 설정을 바꾸지 못했습니다.", L"Drawing_Time", MB_ICONINFORMATION); }
static void drawToggle(Graphics &g, float x, float y, bool on) {
    box(g, x, y, 44, 26, 13, on ? BLUE : Color(255, 209, 214, 219)); box(g, on ? x + 21 : x + 3, y + 3, 20, 20, 10, Color(255, 255, 255, 255));
}
static float drawEntry(Graphics &g, const Entry &e, float y, bool bullet) {
    text(g, e.head, g_bold, 15, SP, y, INK); if (*e.side) text(g, e.side, g_med, 12, SW - SP, y + 2, SUB, 2);
    y += 28;
    for (auto s : e.lines) {
        float in = bullet ? 12 : 0; if (bullet) box(g, SP + 1, y + 7, 4, 4, 2, BARS);
        for (auto &l : wrap(g, s, g_med, 13, SW - 2 * SP - in - 8)) { text(g, l, g_med, 13, SP + in, y, Color(255, 78, 89, 104)); y += 20; }
        y += bullet ? 3 : 6;
    }
    return y + 18;
}
static float drawRow(Graphics &g, float y, const W &t, const W &d, int id, bool on) {
    text(g, t, g_med, 15, SP, y, INK); text(g, d, g_med, 12, SP, y + 23, SUB); drawToggle(g, SW - SP - 44, y + 6, on);
    g_spots.push_back({ RectF(SP - 8, y - 9, SW - 2 * SP + 16, 56), id }); return y + 66;
}
static bool g_setDrag; static float thumbH(float h) { float v = h - STOP; return max(30.f, v * v / (v + g_setMax)); }      // 스크롤바 손잡이
static void drawPick(Graphics &g, float y, int n, const W *name, int sel, int id) {      // 여럿 중 하나를 고르는 버튼 줄
    float w = (SW - 2 * SP - 6 * (n - 1)) / n;
    for (int i = 0; i < n; i++) { float x = SP + i * (w + 6); box(g, x, y, w, 38, 10, i == sel ? PALE : g_setHot == id + i ? Color(255, 234, 237, 240) : LINE); text(g, name[i], g_med, 13, x + w / 2, y + 10, i == sel ? BLUE : INK, 1); g_spots.push_back({ RectF(x, y, w, 38), id + i }); }
}
static void drawSettings(Graphics &g, float h) {
    static const wchar_t *TABS[] = { L"설정", L"앱 정보", L"개발 기록" };
    g.Clear(Color(255, 255, 255, 255)); g_spots.clear(); float y = STOP + 22 - g_setY, x = SP;
    if (g_setTab == 0) {
        if (!g_demo) {
            static const W TOOL[] = { L"태블릿 펜", L"마우스", L"둘 다" }; text(g, L"그리는 도구", g_med, 15, SP, y, INK); y += 30; drawPick(g, y, 3, TOOL, g_input, S_INPUT);
            y += 46; if (g_input != IN_PEN) text(g, L"마우스는 그림 프로그램 안에서 왼쪽 버튼을 누른 채 그을 때만 셉니다.", g_med, 12, SP, y, SUB); y += g_input != IN_PEN ? 34 : 14;
        }
        {
            const int n = ARRAYSIZE(IDLE_S); W name[n]; int sel = 0; for (int i = 0; i < n; i++) { name[i] = IDLE_S[i] ? std::to_wstring(IDLE_S[i]) + L"초" : L"바로"; if (IDLE_S[i] == idleNow()) sel = i; }
            text(g, !penOn() ? L"마우스를 뗀 뒤 멈추기까지" : mouseOn() ? L"펜이나 마우스를 뗀 뒤 멈추기까지" : L"펜을 뗀 뒤 멈추기까지", g_med, 15, SP, y, INK); drawPick(g, y + 30, n, name, sel, S_IDLE);
            text(g, idleNow() ? L"생각하는 시간도 이만큼 셉니다. 다른 창으로 가면 바로 멈춥니다." : L"떼는 순간 멈춥니다. 긋는 동안만 셉니다.", g_med, 12, SP, y + 76, SUB); y += 110;
        }
        y = drawRow(g, y, L"작업 표시줄에 표시", L"꺼도 알림 영역의 아이콘은 남습니다.", S_TASKBAR, g_task != 0);
        if (!g_demo) y = drawRow(g, y, L"PC를 켜면 자동으로 띄우기", L"로그인하면 바탕화면에 바로 나옵니다.", S_AUTORUN, autorun());
        y = drawRow(g, y, L"그릴 때 작은 시간 표시", L"꺼도 시간은 계속 잽니다.", S_MINI, g_miniPos < 5);
        if (g_miniPos < 5) {
            y -= 6; box(g, SP, y, SW - 2 * SP, 38, 10, g_unlock ? BLUE : g_custom ? PALE : g_setHot == S_MOVE ? Color(255, 234, 237, 240) : LINE);
            text(g, g_unlock ? L"원하는 곳으로 끌어 놓은 뒤 여기를 누르면 고정" : g_custom ? L"직접 옮긴 위치 사용 중. 다시 옮기기" : L"작은 시간을 마우스로 끌어서 옮기기", g_med, 13, SW / 2, y + 10, g_unlock ? Color(255, 255, 255, 255) : g_custom ? BLUE : INK, 1); g_spots.push_back({ RectF(SP, y, SW - 2 * SP, 38), S_MOVE }); y += 62;
        }
        if (canHide()) y = drawRow(g, y, L"방송 화면에서 숨기기", L"내 화면에만 보입니다. 방송 전에 미리보기로 확인하세요.", S_CAPTURE, getNum(L"hideCapture", 0) != 0);
        { float w = (SW - 2 * SP - 8) / 2; const wchar_t *N[] = { L"사용법 다시 보기", L"테스트 결과 파일 만들기" }; for (int i = 0; i < 2; i++) { float bx = SP + i * (w + 8); box(g, bx, y, w, 40, 12, g_setHot == S_GUIDE + i ? Color(255, 234, 237, 240) : LINE); text(g, N[i], g_med, 13, bx + w / 2, y + 11, INK, 1); g_spots.push_back({ RectF(bx, y, w, 40), S_GUIDE + i }); } y += 62; }
        W apps = getStr(L"apps"); std::replace(apps.begin(), apps.end(), L'|', L' ');
        text(g, L"직접 추가한 그림 프로그램", g_med, 15, SP, y, INK); y += 25;
        for (auto &l : wrap(g, apps.empty() ? L"없음. 프로그램을 한 번 클릭한 뒤 큰 창을 오른쪽 클릭하면 추가할 수 있습니다." : apps, g_med, 12, SW - 2 * SP)) { text(g, l, g_med, 12, SP, y, SUB); y += 18; }
        if (!apps.empty()) { y += 6; box(g, SP, y, 72, 32, 10, g_setHot == S_CLEARAPPS ? Color(255, 234, 237, 240) : LINE); text(g, L"지우기", g_med, 12, SP + 36, y + 8, INK, 1); g_spots.push_back({ RectF(SP, y, 72, 32), S_CLEARAPPS }); y += 40; }
    } else if (g_setTab == 1) {
        text(g, g_demo ? L"Drawing_Time_Demo" : L"Drawing_Time", g_bold, 22, SP, y, INK); text(g, APP_VERSION, g_med, 13, SW - SP, y + 8, SUB, 2); y += 48;
        for (auto &e : ABOUT) y = drawEntry(g, e, y, false);
    } else for (auto &e : HISTORY) y = drawEntry(g, e, y, true);
    g_setMax = max(0.f, y + g_setY + 8 - h); std::vector<Spot> tabs;
    // 탭은 내용 위에 그려 스크롤해도 남는다
    box(g, 0, 0, SW, STOP, 0, Color(255, 255, 255, 255)); box(g, 0, STOP - 1, SW, 1, 0, Color(255, 229, 232, 235));
    for (int i = 0; i < 3; i++) {
        float w = textW(g, TABS[i], g_bold, 16); bool sel = i == g_setTab; text(g, TABS[i], g_bold, 16, x, 22, sel ? INK : g_setHot == S_TAB + i ? SUB : Color(255, 139, 149, 161));
        if (sel) box(g, x, STOP - 3, w, 3, 1.5f, INK);
        tabs.push_back({ RectF(x - 8, 10, w + 16, STOP - 12), S_TAB + i }); x += w + 26;
    }
    g_spots.insert(g_spots.begin(), tabs.begin(), tabs.end());
    if (g_setMax > 0) { float th = thumbH(h); box(g, SW - 8, STOP + 4 + (h - STOP - th - 8) * g_setY / g_setMax, 4, th, 2, g_setDrag ? Color(255, 139, 149, 161) : Color(255, 209, 214, 219)); }
    if (g_setFocus >= 0 && g_setFocus < (int)g_spots.size()) { RectF r = g_spots[g_setFocus].r; GraphicsPath p; rrect(p, r.X, r.Y, r.Width, r.Height, 8); Pen pen(BLUE, 1.6f); g.DrawPath(&pen, &p); }
}
static int spotAt(float x, float y) { for (auto &s : g_spots) if ((y >= STOP || s.id < S_TASKBAR) && s.r.Contains(x, y)) return s.id; return 0; }
static void setAct(int id) {
    if (id >= S_TAB && id < S_TAB + 3) { if (g_setTab != id - S_TAB) { g_setTab = id - S_TAB; g_setY = 0; } }
    else if (id == S_TASKBAR) { setNum(L"taskbar", !g_task); taskButton(!g_task); if (g_set) SetForegroundWindow(g_set); }
    else if (id == S_AUTORUN) toggleAutorun(g_set);
    else if (id == S_MINI) setMini(g_miniPos < 5 ? 5 : (int)min((DWORD)4, getNum(L"miniLast", 0)));
    else if (id == S_CAPTURE) toggleCapture(g_set);
    else if (id == S_GUIDE) openGuide(0);
    else if (id == S_REPORT) makeReport(g_set);
    else if (id == S_CLEARAPPS) setStr(L"apps", L"");
    else if (id == S_MOVE) { toggleUnlock(); tick(); }
    else if (id >= S_IDLE && id < S_IDLE + (int)ARRAYSIZE(IDLE_S)) setIdle(IDLE_S[id - S_IDLE]);
    else if (id >= S_INPUT && id < S_INPUT + 3) { setInput(id - S_INPUT); tick(); }
}
static void setScroll(float d) { g_setY = max(0.f, min(g_setMax, g_setY + d)); }
static bool g_shift;                           // 이 앱의 창이 받은 키 메시지만으로 Shift+Tab을 구분한다. 키보드 상태를 따로 묻지 않는다
static void trackShift(UINT m, WPARAM w) { if (m == WM_KILLFOCUS || m == WM_SETFOCUS) g_shift = false; else if (w == VK_SHIFT && (m == WM_KEYDOWN || m == WM_KEYUP)) g_shift = m == WM_KEYDOWN; }
static LRESULT CALLBACK setProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static float grab; trackShift(m, w);
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r); Canvas c(SW, r.bottom / g_scale); drawSettings(*c.g, r.bottom / g_scale);
        if (g_setY > g_setMax) { g_setY = g_setMax; drawSettings(*c.g, r.bottom / g_scale); }
        c.g->Flush(FlushIntentionSync); BitBlt(dc, 0, 0, r.right, r.bottom, c.dc, 0, 0, SRCCOPY); EndPaint(h, &ps); return 0; }
    case WM_MOUSEMOVE: {
        if (g_setDrag) {                       // 스크롤바를 끄는 중
            RECT r; GetClientRect(h, &r); float ch = r.bottom / g_scale, th = thumbH(ch); g_setY = max(0.f, min(g_setMax, (GET_Y_LPARAM(l) / g_scale - STOP - 4 - grab) / max(1.f, ch - STOP - th - 8) * g_setMax)); InvalidateRect(h, 0, FALSE); return 0;
        }
        int k = spotAt(GET_X_LPARAM(l) / g_scale, GET_Y_LPARAM(l) / g_scale); SetCursor(LoadCursor(0, k ? IDC_HAND : IDC_ARROW));
        if (k != g_setHot) { g_setHot = k; InvalidateRect(h, 0, FALSE); }
        TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); return 0; }
    case WM_LBUTTONUP: if (g_setDrag) ReleaseCapture(); return 0;
    case WM_CAPTURECHANGED: g_setDrag = false; InvalidateRect(h, 0, FALSE); return 0;
    case WM_MOUSELEAVE: g_setHot = 0; InvalidateRect(h, 0, FALSE); return 0;
    case WM_LBUTTONDOWN: if (g_setMax > 0 && GET_X_LPARAM(l) / g_scale >= SW - 14 && GET_Y_LPARAM(l) / g_scale >= STOP) {
            RECT r; GetClientRect(h, &r); float ch = r.bottom / g_scale, th = thumbH(ch), top = STOP + 4 + (ch - STOP - th - 8) * g_setY / g_setMax, y = GET_Y_LPARAM(l) / g_scale; grab = y >= top && y < top + th ? y - top : th / 2; g_setDrag = true; SetCapture(h); SendMessageW(h, WM_MOUSEMOVE, w, l); return 0;
        }
        g_setFocus = -1; setAct(spotAt(GET_X_LPARAM(l) / g_scale, GET_Y_LPARAM(l) / g_scale)); InvalidateRect(h, 0, FALSE); return 0;
    case WM_MOUSEWHEEL: setScroll(-GET_WHEEL_DELTA_WPARAM(w) / 120.f * 60); InvalidateRect(h, 0, FALSE); return 0;
    case WM_KEYDOWN: {
        int n = (int)g_spots.size();
        if (w == VK_ESCAPE) { DestroyWindow(h); return 0; }
        if (w == VK_TAB && n) g_setFocus = g_shift ? (g_setFocus <= 0 ? n - 1 : g_setFocus - 1) : (g_setFocus + 1) % n;
        else if ((w == VK_SPACE || w == VK_RETURN) && g_setFocus >= 0 && g_setFocus < n) setAct(g_spots[g_setFocus].id);
        else if (w == VK_LEFT || w == VK_RIGHT) { setAct(S_TAB + (g_setTab + (w == VK_RIGHT ? 1 : 2)) % 3); g_setFocus = -1; }
        else if (w == VK_DOWN || w == VK_UP) setScroll(w == VK_DOWN ? 40.f : -40.f);
        else if (w == VK_NEXT || w == VK_PRIOR) setScroll(w == VK_NEXT ? 400.f : -400.f);
        InvalidateRect(h, 0, FALSE); return 0; }
    case WM_DESTROY: g_set = 0; g_setHot = 0; g_setFocus = -1; return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void openSettings() {
    if (g_set) { ShowWindow(g_set, SW_RESTORE); SetForegroundWindow(g_set); return; }
    const DWORD st = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX; MONITORINFO m; m.cbSize = sizeof m; GetMonitorInfoW(MonitorFromWindow(g_wnd, MONITOR_DEFAULTTOPRIMARY), &m);
    RECT r = { 0, 0, (LONG)(SW * g_scale), (LONG)(SH * g_scale) }; AdjustWindowRect(&r, st, FALSE); int w = r.right - r.left, h = min((int)(r.bottom - r.top), (int)(m.rcWork.bottom - m.rcWork.top));
    g_setY = 0; g_setTab = 0;
    g_set = CreateWindowExW(0, L"DrawTimeSettings", L"Drawing_Time 설정", st, (m.rcWork.left + m.rcWork.right - w) / 2, (m.rcWork.top + m.rcWork.bottom - h) / 2, w, h, 0, 0, g_inst, 0);
    if (g_set) { ShowWindow(g_set, SW_SHOW); SetForegroundWindow(g_set); }
}
