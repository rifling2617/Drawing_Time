// 설정 창: 설정, 앱 정보, 개발 기록. main.cpp의 그리기 도구와 설정 함수를 쓴다.
#pragma once
#include "about.h"
enum { S_TAB = 1, S_TASKBAR = 10, S_AUTORUN, S_MINI, S_CLEARAPPS, S_CAPTURE, S_GUIDE, S_REPORT, S_MOVE, S_COPY, S_ALPHA, S_THEME = 20, S_CLOSE = 28, S_INPUT = 30, S_IDLE = 40, S_QUOTE = 50, S_INFO = 60 };
static int g_copied; static i64 g_copyT;     // 메일 주소 복사의 결과(1 복사함, 2 못 함)와 그 시각. 잠시 뒤 원래 글로 돌아온다
const i64 COPY_MS = 2500;
static int g_setPress; static i64 g_setPressT = -10000; static bool g_setSlide;      // 방금 누른 버튼, 투명도 막대를 끄는 중
struct Spot { RectF r; int id; };
static int g_setTab, g_setHot, g_setFocus = -1; static float g_setY, g_setMax; static std::vector<Spot> g_spots;
const float SW = 440, SH = 664, SP = 24, STOP = 64;           // 창 크기, 여백, 탭 높이

static bool copyMail(); static bool canHide(); static void toggleCapture(HWND owner); static void openGuide(int step); static void makeReport(HWND owner);
static void setMini(int pos) {                 // 끌 때 쓰던 위치를 기억해 두었다가 다시 켤 때 쓴다
    if (pos == 5) setUnlock(false);
    if (pos == 5 && g_miniPos != 5) setNum(L"miniLast", g_miniPos);
    g_miniPos = pos; setNum(L"mini", pos);
}
static void toggleAutorun(HWND owner) { if (!setAutorun(!autorun())) MessageBoxW(owner, L"자동 실행 설정을 바꾸지 못했습니다.", L"Drawing_Time", MB_ICONINFORMATION); }
static void drawToggle(Graphics &g, float x, float y, bool on, float p = 1) {      // p: 바뀐 뒤 손잡이가 옮겨 간 정도
    box(g, x, y, 44, 26, 13, on ? ACC : OFF); box(g, x + 3 + 18 * (on ? p : 1 - p), y + 3, 20, 20, 10, on ? ONACC : BG);
}
static float pressOf(int id) { return g_setPress == id ? ease(prog(g_setPressT, 220)) : 1; }
static float drawEntry(Graphics &g, const Entry &e, float y, bool bullet) {
    text(g, e.head, g_bold, 15, SP, y, INK); if (*e.side) text(g, e.side, g_med, 12, SW - SP, y + 2, SUB, 2);
    y += 28;
    for (auto s : e.lines) {
        float in = bullet ? 12 : 0; if (bullet) box(g, SP + 1, y + 7, 4, 4, 2, BARS);
        for (auto &l : wrap(g, s, g_med, 13, SW - 2 * SP - in - 8)) { text(g, l, g_med, 13, SP + in, y, TX); y += 20; }
        y += bullet ? 3 : 6;
    }
    return y + 18;
}
// ---- i 아이콘과 설명 풍선(Tooltip): 마우스를 올리거나 Tab으로 고르면 나온다 ----
enum { I_IDLE, I_MINI, I_CAPTURE };
static const wchar_t *penName() { return !penOn() ? L"마우스를" : mouseOn() ? L"펜이나 마우스를" : L"펜을"; }
static std::vector<W> infoText(int k) {
    if (k == I_IDLE) return { W(penName()) + L" 떼도 타이머가 바로 멈추지 않고, 여기서 고른 시간만큼 더 갑니다. 생각하느라 잠깐 손을 뗀 시간도 작업으로 세기 위해서입니다.",
        L"예: [10초]를 고르면, 떼고 10초 안에 다시 그을 때는 끊기지 않고 이어집니다. 10초가 지나면 멈추고, 다시 그으면 이어서 갑니다.",
        L"[바로 멈춤]은 긋는 동안만 셉니다.", L"무엇을 골라도 그림 프로그램이 아닌 창으로 넘어가면 바로 멈춥니다." };
    if (k == I_MINI) return { L"그림 프로그램을 쓰는 동안 화면 맨 위에 오늘 그림 그린 시간이 작은 창으로 뜹니다. 클릭과 펜은 그대로 통과합니다.", L"작은 창의 자물쇠를 누르면 옮길 수 있고, X를 누르면 꺼집니다." };
    return { L"켜면 OBS 같은 방송 프로그램이나 화면 녹화에 이 앱의 창이 나오지 않습니다. 내 모니터에는 그대로 보입니다." };
}
static void drawInfo(Graphics &g, const W &title, float y, int k) {      // 제목 오른쪽의 i
    float cx = SP + textW(g, title, g_med, 15) + 16, cy = y + 10; bool hot = g_setHot == S_INFO + k; Color c = hot ? ACCTX : SUB;
    Pen p(c, 1.4f); g.DrawEllipse(&p, cx - 7.5f, cy - 7.5f, 15.f, 15.f); box(g, cx - 1, cy - 4.4f, 2, 2, 1, c); box(g, cx - .8f, cy - 1.2f, 1.6f, 5.4f, .8f, c); g_spots.push_back({ RectF(cx - 12, cy - 12, 24, 24), S_INFO + k });
}
static void drawTip(Graphics &g, float h) {
    int id = g_setHot >= S_INFO ? g_setHot : g_setFocus >= 0 && g_setFocus < (int)g_spots.size() ? g_spots[g_setFocus].id : 0; if (id < S_INFO) return;
    for (auto &s : g_spots) if (s.id == id) {
        const float w = SW - 2 * SP, in = w - 32; std::vector<std::vector<W>> all; float th = 20; for (auto &t : infoText(id - S_INFO)) { all.push_back(wrap(g, t, g_med, 13, in)); th += all.back().size() * 20 + 6; }
        float y = s.r.GetBottom() + 4; if (y + th > h - 8) y = max(8.f, s.r.Y - 4 - th); box(g, SP, y, w, th, 12, TIPBG); y += 13;      // 아래가 좁으면 위에 띄운다
        for (auto &p : all) { for (auto &l : p) { text(g, l, g_med, 13, SP + 16, y, WHITE); y += 20; } y += 6; } return;
    }
}
static float drawRow(Graphics &g, float y, const W &t, const W &d, int id, bool on, int info = -1) {
    if (info >= 0) drawInfo(g, t, y, info);
    text(g, t, g_med, 15, SP, y, INK); text(g, d, g_med, 12, SP, y + 23, SUB); drawToggle(g, SW - SP - 44, y + 6, on, pressOf(id));
    g_spots.push_back({ RectF(SP - 8, y - 9, SW - 2 * SP + 16, 56), id }); return y + 66;
}
static bool g_setDrag; static float thumbH(float h) { float v = h - STOP; return max(30.f, v * v / (v + g_setMax)); }      // 스크롤바 손잡이
static void drawPick(Graphics &g, float y, int n, const W *name, int sel, int id) {      // 여럿 중 하나를 고르는 버튼 줄
    float w = (SW - 2 * SP - 6 * (n - 1)) / n;
    for (int i = 0; i < n; i++) { float x = SP + i * (w + 6); box(g, x, y, w, 38, 10, i == sel ? PALE : g_setHot == id + i ? HOV : LINE); text(g, name[i], g_med, 13, x + w / 2, y + 10, i == sel ? ACCTX : INK, 1); g_spots.push_back({ RectF(x, y, w, 38), id + i }); }
}
static void drawButton(Graphics &g, float y, float w, const W &name, int id) { box(g, SP, y, w, 40, 12, g_setHot == id ? HOV : LINE); text(g, name, g_med, 13, SP + w / 2, y + 11, INK, 1); g_spots.push_back({ RectF(SP, y, w, 40), id }); }
static float drawHead(Graphics &g, float y, const W &t, const W &d) { text(g, t, g_med, 15, SP, y, INK); text(g, d, g_med, 12, SP, y + 23, SUB); return y + 50; }      // 제목과 설명. 버튼은 그 아래에 둔다
static void drawCopy(Graphics &g, float y) {   // 누르면 색이 차오르고 체크 표시와 함께 결과를 알린다
    const float w = SW - 2 * SP; drawButton(g, y, w, g_copied ? L"" : L"주소 복사", S_COPY); if (!g_copied) return;
    const float p = ease(prog(g_copyT, 260)); const W s = g_copied == 1 ? L"메일 주소가 복사되었습니다" : L"복사하지 못했습니다. 한 번 더 눌러 주세요"; box(g, SP + w / 2 * (1 - p), y, w * p, 40, 12, ACC); const float tw = textW(g, s, g_bold, 13), x = SP + (w - tw) / 2 + (g_copied == 1 ? 11 : 0); text(g, s, g_bold, 13, x, y + 11, fade(ONACC, p));
    if (g_copied == 1) { Pen n(fade(ONACC, p), 2.2f); n.SetStartCap(LineCapRound); n.SetEndCap(LineCapRound); n.SetLineJoin(LineJoinRound); PointF v[3] = { PointF(x - 20, y + 20), PointF(x - 16, y + 24), PointF(x - 9, y + 15.5f) }; g.DrawLines(&n, v, 3); }
}
static const wchar_t *THEMES[THEME_N] = { L"시스템", L"빨강", L"주황", L"노랑", L"초록", L"파랑", L"남색", L"보라" };
static float drawThemes(Graphics &g, float y) {
    y = drawHead(g, y, L"앱의 색 테마", L"Windows의 밝은 모드와 어두운 모드에 맞춰 밝기가 저절로 바뀝니다."); const float w = (SW - 2 * SP - 18) / 4;
    for (int i = 0; i < THEME_N; i++) {
        const float x = SP + i % 4 * (w + 6), t = y + i / 4 * 44; const bool sel = i == g_theme; const Palette p = palette(i, g_dark); box(g, x, t, w, 38, 10, sel ? ACC : g_setHot == S_THEME + i ? HOV : LINE); if (sel) box(g, x + 2, t + 2, w - 4, 34, 8, PALE);
        if (i) box(g, x + 14, t + 11, 16, 16, 8, Color(255, (BYTE)p.acc.r, (BYTE)p.acc.g, (BYTE)p.acc.b)); else { box(g, x + 14, t + 11, 16, 16, 8, Color(255, 25, 25, 25)); SolidBrush b(Color(255, 240, 240, 240)); g.FillPie(&b, x + 15.2f, t + 12.2f, 13.6f, 13.6f, 90.f, 180.f); }      // 시스템은 흑백 반반
        text(g, THEMES[i], g_med, 13, x + 38, t + 10, sel ? ACCTX : INK); g_spots.push_back({ RectF(x, t, w, 38), S_THEME + i });
    }
    return y + 44 + 38 + 24;
}
const float AX = SP + 10, AW = SW - 2 * SP - 70;      // 투명도 막대의 왼쪽과 길이
static float drawAlpha(Graphics &g, float y) {
    text(g, L"창의 투명도", g_med, 15, SP, y, INK); text(g, L"큰 창과 작은 시간 창이 함께 투명해집니다.", g_med, 12, SP, y + 23, SUB); const float cy = y + 60, k = AW * g_clear / CLEAR_MAX; const bool hot = g_setSlide || g_setHot == S_ALPHA;
    box(g, AX, cy - 3, AW, 6, 3, OFF); box(g, AX, cy - 3, k, 6, 3, ACC); box(g, AX + k - 10, cy - 10, 20, 20, 10, hot ? ACCHOT : ACC); box(g, AX + k - 4, cy - 4, 8, 8, 4, ONACC); text(g, std::to_wstring(g_clear) + L"%", g_bold, 14, SW - SP, cy - 10, INK, 2);
    g_spots.push_back({ RectF(AX - 10, cy - 15, AW + 20, 30), S_ALPHA }); return y + 96;
}
static void setClear(int v) { v = max(0, min(CLEAR_MAX, v)); if (v == g_clear) return; g_clear = v; setNum(L"clear", v); applyLook(); }      // 설정값 "clear"는 직접 바꿀 때만 저장한다
static const wchar_t *CLOSE_ON = L"지금: X를 누르면 창만 닫히고 시간은 계속 잽니다.", *CLOSE_OFF = L"지금: X를 누르면 프로그램이 완전히 꺼집니다.";
static void drawSettings(Graphics &g, float h) {
    static const wchar_t *TABS[] = { L"설정", L"앱 정보", L"개발 기록" };
    g.Clear(BG); g_spots.clear(); float y = STOP + 22 - g_setY, x = SP;
    if (g_setTab == 0) {
        if (!g_demo) {
            static const W TOOL[] = { L"태블릿 펜", L"마우스", L"둘 다" }; text(g, L"그리는 도구", g_med, 15, SP, y, INK); y += 30; drawPick(g, y, 3, TOOL, g_input, S_INPUT);
            y += 46; if (g_input != IN_PEN) text(g, L"마우스는 그림 프로그램 안에서 왼쪽 버튼을 누른 채 그을 때만 셉니다.", g_med, 12, SP, y, SUB); y += g_input != IN_PEN ? 34 : 14;
        }
        {
            const int n = ARRAYSIZE(IDLE_S); W name[n]; int sel = 0; for (int i = 0; i < n; i++) { name[i] = IDLE_S[i] ? std::to_wstring(IDLE_S[i]) + L"초" : L"바로 멈춤"; if (IDLE_S[i] == idleNow()) sel = i; }
            W t = W(penName()) + L" 뗀 뒤 타이머가 계속 가는 시간"; text(g, t, g_med, 15, SP, y, INK); drawInfo(g, t, y, I_IDLE); drawPick(g, y + 30, n, name, sel, S_IDLE);
            text(g, idleNow() ? W(penName()) + L" 떼도 " + std::to_wstring(idleNow()) + L"초 동안은 타이머가 가고, 그 뒤에 멈춥니다." : W(penName()) + L" 떼는 순간 타이머가 멈춥니다.", g_med, 12, SP, y + 76, SUB); y += 110;
        }
        y = drawRow(g, y, L"작업 표시줄에 표시", L"표시를 꺼도 알림 영역의 아이콘은 남습니다.", S_TASKBAR, g_task != 0);
        if (!g_demo) y = drawRow(g, y, L"PC를 켜면 자동으로 띄우기", L"Windows에 로그인하면 큰 창이 바로 나옵니다.", S_AUTORUN, autorun());
        y = drawRow(g, y, L"X를 눌러도 백그라운드에서 계속 실행", closeQuits() ? CLOSE_OFF : CLOSE_ON, S_CLOSE, !closeQuits());
        y = drawRow(g, y, L"그릴 때 작은 시간 표시", L"작은 창을 꺼도 그림 그린 시간은 계속 잽니다.", S_MINI, g_miniPos < 5, I_MINI);
        if (g_miniPos < 5) {
            y -= 6; box(g, SP, y, SW - 2 * SP, 38, 10, g_unlock ? ACC : g_custom ? PALE : g_setHot == S_MOVE ? HOV : LINE);
            text(g, g_unlock ? L"작은 시간 창을 끌어 놓은 뒤 여기를 누르면 고정됩니다" : g_custom ? L"작은 시간 창을 다시 옮기기(지금은 직접 옮긴 위치)" : L"작은 시간 창을 마우스로 끌어서 옮기기", g_med, 13, SW / 2, y + 10, g_unlock ? ONACC : g_custom ? ACCTX : INK, 1); g_spots.push_back({ RectF(SP, y, SW - 2 * SP, 38), S_MOVE }); y += 62;
        }
        if (canHide()) y = drawRow(g, y, L"방송 화면에서 숨기기", L"이 앱의 창이 내 화면에만 보입니다. 방송 전에 확인하세요.", S_CAPTURE, getNum(L"hideCapture", 0) != 0, I_CAPTURE);
        y = drawThemes(g, y); y = drawAlpha(g, y);
        {
            const int n = ARRAYSIZE(QUOTE_MINS); W name[n]; int sel = 0; for (int i = 0; i < n; i++) { int m = QUOTE_MINS[i]; name[i] = m == DAY_MIN ? W(L"하루") : hm(m * 60000LL); if (m == g_quoteMin) sel = i; }
            text(g, L"명언이 바뀌는 시간", g_med, 15, SP, y, INK); drawPick(g, y + 30, n, name, sel, S_QUOTE); text(g, L"큰 창의 명언 칸을 누르면 기다리지 않아도 명언이 바로 바뀝니다.", g_med, 12, SP, y + 76, SUB); y += 110;
        }
        y = drawHead(g, y, L"의견 보내기", L"불편한 점이나 바라는 점을 메일로 알려 주세요. " DEV_MAIL); drawCopy(g, y); y += 64;
        y = drawHead(g, y, L"사용법", L"처음 켰을 때 나온 안내를 처음부터 다시 봅니다."); drawButton(g, y, SW - 2 * SP, L"사용법 다시 보기", S_GUIDE); y += 64;
        y = drawHead(g, y, L"테스트 결과 파일", L"문제를 알릴 때 메일에 붙일 파일을 바탕화면에 만듭니다."); drawButton(g, y, SW - 2 * SP, L"테스트 결과 파일 만들기", S_REPORT); y += 64;
        W apps = getStr(L"apps"); std::replace(apps.begin(), apps.end(), L'|', L' ');
        text(g, L"직접 추가한 그림 프로그램", g_med, 15, SP, y, INK); y += 25;
        for (auto &l : wrap(g, apps.empty() ? L"없음. 프로그램을 한 번 클릭한 뒤 큰 창을 오른쪽 클릭하면 추가할 수 있습니다." : apps, g_med, 12, SW - 2 * SP)) { text(g, l, g_med, 12, SP, y, SUB); y += 18; }
        if (!apps.empty()) { y += 6; box(g, SP, y, 72, 32, 10, g_setHot == S_CLEARAPPS ? HOV : LINE); text(g, L"지우기", g_med, 12, SP + 36, y + 8, INK, 1); g_spots.push_back({ RectF(SP, y, 72, 32), S_CLEARAPPS }); y += 40; }
    } else if (g_setTab == 1) {
        text(g, g_demo ? L"Drawing_Time_Demo" : L"Drawing_Time", g_bold, 22, SP, y, INK); text(g, APP_VERSION, g_med, 13, SW - SP, y + 8, SUB, 2); y += 48;
        for (auto &e : ABOUT) y = drawEntry(g, e, y, false);
    } else for (auto &e : HISTORY) y = drawEntry(g, e, y, true);
    g_setMax = max(0.f, y + g_setY + 8 - h); std::vector<Spot> tabs; for (auto &p : g_spots) if (p.id == g_setPress && p.id != S_COPY) flash(g, p.r, 12, g_setPressT);
    // 탭은 내용 위에 그려 스크롤해도 남는다
    box(g, 0, 0, SW, STOP, 0, BG); box(g, 0, STOP - 1, SW, 1, 0, EDGE);
    for (int i = 0; i < 3; i++) {
        float w = textW(g, TABS[i], g_bold, 16); bool sel = i == g_setTab; if (g_setPress == S_TAB + i) flash(g, RectF(x - 8, 14, w + 16, 38), 10, g_setPressT); text(g, TABS[i], g_bold, 16, x, 22, sel ? INK : g_setHot == S_TAB + i ? TX : SUB);
        if (sel) box(g, x, STOP - 3, w, 3, 1.5f, ACC);
        tabs.push_back({ RectF(x - 8, 10, w + 16, STOP - 12), S_TAB + i }); x += w + 26;
    }
    g_spots.insert(g_spots.begin(), tabs.begin(), tabs.end());
    if (g_setMax > 0) { float th = thumbH(h); box(g, SW - 8, STOP + 4 + (h - STOP - th - 8) * g_setY / g_setMax, 4, th, 2, g_setDrag ? SUB : OFF); }
    drawTip(g, h);
    if (g_setFocus >= 0 && g_setFocus < (int)g_spots.size()) { RectF r = g_spots[g_setFocus].r; GraphicsPath p; rrect(p, r.X, r.Y, r.Width, r.Height, 8); Pen pen(ACCTX, 1.6f); g.DrawPath(&pen, &p); }
}
static int spotAt(float x, float y) { for (auto &s : g_spots) if ((y >= STOP || s.id < S_TASKBAR) && s.r.Contains(x, y)) return s.id; return 0; }
static void setAct(int id) {
    g_copied = 0; g_setPress = id; g_setPressT = now(); if (g_set && id) SetTimer(g_set, 1, 15, 0);
    if (id >= S_TAB && id < S_TAB + 3) { if (g_setTab != id - S_TAB) { g_setTab = id - S_TAB; g_setY = 0; } }
    else if (id == S_TASKBAR) { setNum(L"taskbar", !g_task); taskButton(!g_task); if (g_set) SetForegroundWindow(g_set); }
    else if (id == S_AUTORUN) toggleAutorun(g_set);
    else if (id == S_CLOSE) setNum(L"closeQuit", !closeQuits());
    else if (id == S_MINI) setMini(g_miniPos < 5 ? 5 : (int)min((DWORD)4, getNum(L"miniLast", 0)));
    else if (id == S_CAPTURE) toggleCapture(g_set);
    else if (id == S_GUIDE) openGuide(0);
    else if (id == S_COPY) { g_copied = copyMail() ? 1 : 2; g_copyT = now(); }
    else if (id == S_REPORT) makeReport(g_set);
    else if (id == S_CLEARAPPS) setStr(L"apps", L"");
    else if (id >= S_THEME && id < S_THEME + THEME_N) { g_theme = id - S_THEME; setNum(L"theme", g_theme); applyLook(); }      // 설정값 "theme"은 직접 고를 때만 저장한다
    else if (id == S_MOVE) { toggleUnlock(); tick(); }
    else if (id >= S_IDLE && id < S_IDLE + (int)ARRAYSIZE(IDLE_S)) setIdle(IDLE_S[id - S_IDLE]);
    else if (id >= S_QUOTE && id < S_QUOTE + (int)ARRAYSIZE(QUOTE_MINS)) { setQuoteMin(QUOTE_MINS[id - S_QUOTE]); tick(); }
    else if (id >= S_INPUT && id < S_INPUT + 3) { setInput(id - S_INPUT); tick(); }
}
static void setScroll(float d) { g_setY = max(0.f, min(g_setMax, g_setY + d)); }
static void showFocus(float h) {               // Tab으로 고른 것이 화면 밖이면 보이는 곳까지 스크롤한다
    if (g_setFocus < 0 || g_setFocus >= (int)g_spots.size() || g_spots[g_setFocus].id < S_TASKBAR) return;
    RectF r = g_spots[g_setFocus].r; float old = g_setY; if (r.Y < STOP + 8) setScroll(r.Y - STOP - 8); else if (r.GetBottom() > h - 8) setScroll(r.GetBottom() - h + 8);
    for (auto &s : g_spots) if (s.id >= S_TASKBAR) s.r.Y += old - g_setY;      // 다시 그리기 전에 Tab을 또 눌러도 맞게 한다
}
static float clientH(HWND h) { RECT r; GetClientRect(h, &r); return r.bottom / g_scale; }
static bool g_shift;                           // 이 앱의 창이 받은 키 메시지만으로 Shift+Tab을 구분한다. 키보드 상태를 따로 묻지 않는다
static void trackShift(UINT m, WPARAM w) { if (m == WM_KILLFOCUS || m == WM_SETFOCUS) g_shift = false; else if (w == VK_SHIFT && (m == WM_KEYDOWN || m == WM_KEYUP)) g_shift = m == WM_KEYDOWN; }
static LRESULT CALLBACK setProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static float grab; trackShift(m, w); auto slide = [&]() { setClear((int)lroundf((GET_X_LPARAM(l) / g_scale - AX) / AW * CLEAR_MAX / 5) * 5); };      // 5%씩
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r); Canvas c(SW, r.bottom / g_scale); drawSettings(*c.g, r.bottom / g_scale);
        if (g_setY > g_setMax) { g_setY = g_setMax; drawSettings(*c.g, r.bottom / g_scale); }
        c.g->Flush(FlushIntentionSync); BitBlt(dc, 0, 0, r.right, r.bottom, c.dc, 0, 0, SRCCOPY); EndPaint(h, &ps); return 0; }
    case WM_TIMER: {                           // 누른 표시가 사라질 때까지만 움직인다
        i64 t = now(); if (g_copied && t - g_copyT > COPY_MS) g_copied = 0; const bool anim = t - g_setPressT < FLASH_MS + 40; if (!anim) { g_setPress = 0; if (g_copied) SetTimer(h, 1, (UINT)max((i64)15, COPY_MS + 20 - (t - g_copyT)), 0); else KillTimer(h, 1); }
        InvalidateRect(h, 0, FALSE); return 0; }
    case WM_MOUSEMOVE: {
        if (g_setSlide) { slide(); return 0; }
        if (g_setDrag) {                       // 스크롤바를 끄는 중
            RECT r; GetClientRect(h, &r); float ch = r.bottom / g_scale, th = thumbH(ch); g_setY = max(0.f, min(g_setMax, (GET_Y_LPARAM(l) / g_scale - STOP - 4 - grab) / max(1.f, ch - STOP - th - 8) * g_setMax)); InvalidateRect(h, 0, FALSE); return 0;
        }
        int k = spotAt(GET_X_LPARAM(l) / g_scale, GET_Y_LPARAM(l) / g_scale); SetCursor(LoadCursor(0, k && k < S_INFO ? IDC_HAND : IDC_ARROW));
        if (k != g_setHot) { g_setHot = k; InvalidateRect(h, 0, FALSE); }
        TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); return 0; }
    case WM_LBUTTONUP: if (g_setDrag || g_setSlide) ReleaseCapture(); return 0;
    case WM_CAPTURECHANGED: g_setDrag = g_setSlide = false; InvalidateRect(h, 0, FALSE); return 0;
    case WM_MOUSELEAVE: g_setHot = 0; InvalidateRect(h, 0, FALSE); return 0;
    case WM_LBUTTONDOWN: if (g_setMax > 0 && GET_X_LPARAM(l) / g_scale >= SW - 14 && GET_Y_LPARAM(l) / g_scale >= STOP) {
            RECT r; GetClientRect(h, &r); float ch = r.bottom / g_scale, th = thumbH(ch), top = STOP + 4 + (ch - STOP - th - 8) * g_setY / g_setMax, y = GET_Y_LPARAM(l) / g_scale; grab = y >= top && y < top + th ? y - top : th / 2; g_setDrag = true; SetCapture(h); SendMessageW(h, WM_MOUSEMOVE, w, l); return 0;
        }
        g_setFocus = -1; { int id = spotAt(GET_X_LPARAM(l) / g_scale, GET_Y_LPARAM(l) / g_scale); if (id == S_ALPHA) { g_setSlide = true; SetCapture(h); slide(); } else setAct(id); } InvalidateRect(h, 0, FALSE); return 0;
    case WM_MOUSEWHEEL: setScroll(-GET_WHEEL_DELTA_WPARAM(w) / 120.f * 60); InvalidateRect(h, 0, FALSE); return 0;
    case WM_KEYDOWN: {
        int n = (int)g_spots.size();
        if (w == VK_ESCAPE) { DestroyWindow(h); return 0; }
        if (w == VK_TAB && n) { g_setFocus = g_shift ? (g_setFocus <= 0 ? n - 1 : g_setFocus - 1) : (g_setFocus + 1) % n; showFocus(clientH(h)); }
        else if ((w == VK_SPACE || w == VK_RETURN) && g_setFocus >= 0 && g_setFocus < n) setAct(g_spots[g_setFocus].id);
        else if ((w == VK_LEFT || w == VK_RIGHT) && g_setFocus >= 0 && g_setFocus < n && g_spots[g_setFocus].id == S_ALPHA) setClear(g_clear + (w == VK_RIGHT ? 5 : -5));
        else if (w == VK_LEFT || w == VK_RIGHT) { setAct(S_TAB + (g_setTab + (w == VK_RIGHT ? 1 : 2)) % 3); g_setFocus = -1; }
        else if (w == VK_DOWN || w == VK_UP) setScroll(w == VK_DOWN ? 40.f : -40.f);
        else if (w == VK_NEXT || w == VK_PRIOR) setScroll(w == VK_NEXT ? 400.f : -400.f);
        InvalidateRect(h, 0, FALSE); return 0; }
    case WM_DESTROY: g_set = 0; g_setHot = g_setPress = g_copied = 0; g_setSlide = false; g_setFocus = -1; return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void openSettings() {
    if (g_set) { ShowWindow(g_set, SW_RESTORE); SetForegroundWindow(g_set); return; }
    const DWORD st = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX; MONITORINFO m; m.cbSize = sizeof m; GetMonitorInfoW(MonitorFromWindow(g_wnd, MONITOR_DEFAULTTOPRIMARY), &m);
    RECT r = { 0, 0, (LONG)(SW * g_scale), (LONG)(SH * g_scale) }; AdjustWindowRect(&r, st, FALSE); int w = r.right - r.left, h = min((int)(r.bottom - r.top), (int)(m.rcWork.bottom - m.rcWork.top));
    g_setY = 0; g_setTab = 0;
    g_set = CreateWindowExW(0, L"DrawTimeSettings", L"Drawing_Time 설정", st, (m.rcWork.left + m.rcWork.right - w) / 2, (m.rcWork.top + m.rcWork.bottom - h) / 2, w, h, 0, 0, g_inst, 0);
    if (g_set) { darkTitle(g_set); ShowWindow(g_set, SW_SHOW); SetForegroundWindow(g_set); }
}
