// Copyright (C) 2026 lantern. SPDX-License-Identifier: GPL-3.0-or-later (전문은 LICENSE)
// Drawing_Time: 그림 프로그램에서 펜으로 실제로 그린 시간만 재서 바탕화면에 보여 준다.
// 입력은 듣기만 한다(Raw Input). 키보드, 화면, 창 제목, 펜 좌표를 기록하지 않는다. 네트워크는 최신 버전을 확인할 때만 쓴다(update.h).
// 마우스를 고르면 그림 프로그램 안에서 왼쪽 버튼을 누른 채 그은 시간도 센다.
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define WINVER 0x0A00
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <gdiplus.h>
extern "C" {
#include <hidusage.h>
#include <hidpi.h>
}
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "core.h"
#include "theme.h"
#include "quotes.h"
using namespace Gdiplus;
using std::max; using std::min;
typedef std::wstring W;

#define WM_TRAY (WM_APP + 1)
#define WM_BIGCLOSE (WM_APP + 2)
enum { M_NEXT = 1, M_ADDAPP, M_SETTINGS, M_RESETPOS, M_QUIT, M_UPDATE };
enum Hit { H_NONE, H_WEEK, H_MONTH, H_QUOTE, H_BAR, H_GEAR, H_MIN, H_MAX, H_CLOSE, H_UPDATE };
const float PI_F = 3.14159265f;
const int DEMO_SPEED = 60;

static HINSTANCE g_inst; static HWND g_wnd, g_toast, g_mini, g_miniX, g_task, g_set, g_guide;
static bool g_demo, g_loadFailed, g_tablet; static float g_scale = 1, g_gScale = 1;
static W g_dir, g_app; static HICON g_icon; static UINT g_taskbarMsg;
static Log g_log; static Tracker g_track; static int g_day; static i64 g_goal; static bool g_dirty; static i64 g_lastSave;

static i64 now() {                       // 밀리초. GetTickCount64는 약 16ms 단위라 떼는 순간을 재기에 거칠다
    static i64 f; LARGE_INTEGER c; if (!f) { QueryPerformanceFrequency(&c); f = c.QuadPart; }
    QueryPerformanceCounter(&c); return c.QuadPart / f * 1000 + c.QuadPart % f * 1000 / f;
}
static int today() { SYSTEMTIME t; GetLocalTime(&t); return dayOf(t.wYear, t.wMonth, t.wDay); }
static float clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float ease(float x) { x = 1 - clamp01(x); return 1 - x * x * x; }
static float prog(i64 since, i64 dur) { return clamp01((float)(now() - since) / dur); }

// ---- 설정 (레지스트리) ----
static const wchar_t *regKey() { return g_demo ? L"Software\\DrawTimeDemo" : L"Software\\DrawTime"; }
static const wchar_t *RUN = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static DWORD getNum(const wchar_t *n, DWORD def) { DWORD v, s = sizeof v; return RegGetValueW(HKEY_CURRENT_USER, regKey(), n, RRF_RT_REG_DWORD, 0, &v, &s) ? def : v; }
static void setNum(const wchar_t *n, DWORD v) { RegSetKeyValueW(HKEY_CURRENT_USER, regKey(), n, REG_DWORD, &v, sizeof v); }
static W getStr(const wchar_t *n) {      // 길이를 먼저 물어 그만큼 읽는다. 칸이 정해져 있으면 긴 목록을 빈 것으로 읽고, 다음에 저장할 때 지워 버린다
    DWORD s = 0; if (RegGetValueW(HKEY_CURRENT_USER, regKey(), n, RRF_RT_REG_SZ, 0, 0, &s)) return L"";
    W b(s / 2 + 1, 0); s = (DWORD)b.size() * 2; return RegGetValueW(HKEY_CURRENT_USER, regKey(), n, RRF_RT_REG_SZ, 0, &b[0], &s) ? L"" : W(b.c_str());
}
static void setStr(const wchar_t *n, const W &v) { RegSetKeyValueW(HKEY_CURRENT_USER, regKey(), n, REG_SZ, v.c_str(), (DWORD)(v.size() + 1) * 2); }
static W exePath() { static wchar_t b[32768]; GetModuleFileNameW(0, b, 32768); return b; }
static bool autorun() { return RegGetValueW(HKEY_CURRENT_USER, RUN, L"DrawTime", RRF_RT_REG_SZ, 0, 0, 0) == 0; }
static bool setAutorun(bool on) {
    if (!on) return !RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, L"DrawTime");
    W v = L"\"" + exePath() + L"\"";
    return !RegSetKeyValueW(HKEY_CURRENT_USER, RUN, L"DrawTime", REG_SZ, v.c_str(), (DWORD)(v.size() + 1) * 2);
}
static bool fromZip();
static void fixAutorun() { if (!fromZip() && autorun()) setAutorun(true); }      // 자동 실행은 사용자가 켤 때만 등록한다. 이미 켜 둔 PC에서 파일을 옮겼으면 경로만 고친다

// ---- 기록 파일 ----
static i64 g_saveFail = -1;              // 저장이 안 되기 시작한 시각. -1이면 정상
static bool saveBad() { return g_loadFailed || (g_saveFail >= 0 && now() - g_saveFail > 15000); }      // 잠깐 잠긴 것은 알리지 않는다
enum { RD_OK, RD_NONE, RD_FAIL };
static int readFile(const wchar_t *name, std::string &s) {
    HANDLE f = CreateFileW((g_dir + name).c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (f == INVALID_HANDLE_VALUE) { DWORD e = GetLastError(); return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? RD_NONE : RD_FAIL; }
    DWORD size = GetFileSize(f, 0), n = 0; if (size > 4 << 20) { CloseHandle(f); return RD_FAIL; }      // 100년치도 1MB가 안 된다
    s.assign(size, 0); bool ok = s.empty() || ReadFile(f, &s[0], (DWORD)s.size(), &n, 0); CloseHandle(f); s.resize(n); return ok ? RD_OK : RD_FAIL;
}
// 예비본(record_backup.txt): 켤 때와 날짜가 바뀔 때 정상 기록을 한 벌 더 둔다. 기록이 갑자기 짧아졌으면 예비본을 덮지 않는다
static Log backupLog() { std::string s; Log b; if (readFile(L"\\record_backup.txt", s) == RD_OK) b.parse(s); return b; }
static void backup() {
    if (g_demo || g_loadFailed || g_dirty || g_log.ms.empty() || g_log.ms.size() < backupLog().ms.size()) return;
    W b = g_dir + L"\\record_backup.txt", t = b + L".tmp";      // 디스크가 가득 차 복사가 끊겨도 앞의 예비본은 남게 한다
    if (!CopyFileW((g_dir + L"\\record.txt").c_str(), t.c_str(), FALSE) || !MoveFileExW(t.c_str(), b.c_str(), MOVEFILE_REPLACE_EXISTING)) DeleteFileW(t.c_str());
}
static void save();
static void load() {
    std::string s; int r = readFile(L"\\record.txt", s); g_loadFailed = r == RD_FAIL; if (r != RD_OK) return;
    if (g_log.parse(s) && !s.empty()) { backup(); return; }
    CopyFileW((g_dir + L"\\record.txt").c_str(), (g_dir + L"\\record_damaged.txt").c_str(), FALSE);     // 다음 저장이 덮어쓰기 전에 원본을 남긴다
    for (auto &e : backupLog().ms) if (g_log.ms.insert(e).second) g_dirty = true;      // 읽지 못한 날짜만 예비본에서 채우고 바로 저장한다
    save();
}
static void save() {
    g_lastSave = now();
    if (g_demo || !g_dirty || g_loadFailed) return;         // 못 읽은 기록을 덮어쓰지 않는다
    if (g_saveFail < 0) g_saveFail = g_lastSave;            // 끝까지 저장하면 지운다
    W p = g_dir + L"\\record.txt", t = p + L".tmp"; std::string s = g_log.text(); DWORD n = 0;
    HANDLE f = CreateFileW(t.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return;
    bool ok = WriteFile(f, s.data(), (DWORD)s.size(), &n, 0) && n == s.size() && FlushFileBuffers(f); CloseHandle(f);
    if (ok && MoveFileExW(t.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { g_dirty = false; g_saveFail = -1; }
}

// ---- 앞에 있는 프로그램 ----
static const wchar_t *APPS[] = { L"clipstudiopaint.exe", L"photoshop.exe", L"sai2.exe", L"sai.exe", L"krita.exe", L"medibangpaintpro.exe",
    L"firealpaca.exe", L"illustrator.exe", L"aseprite.exe", L"blender.exe", L"mspaint.exe" };
static bool g_front, g_desktop; static W g_other, g_frontName;     // g_frontName: 마지막으로 앞에 있던 그림 프로그램
static W lower(W s) { CharLowerW(&s[0]); return s; }
static bool isApp(const W &e) {
    for (auto a : APPS) if (e == a) return true;
    if (e.compare(0, 7, L"painter") == 0) return true;      // Corel Painter는 버전마다 파일 이름이 다르다
    return (L"|" + getStr(L"apps") + L"|").find(L"|" + e + L"|") != W::npos;
}
static W exeOf(DWORD pid) {
    wchar_t p[MAX_PATH] = L""; DWORD n = MAX_PATH; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!h) return L"";
    bool ok = QueryFullProcessImageNameW(h, 0, p, &n); CloseHandle(h); wchar_t *b = wcsrchr(p, L'\\'); return ok ? lower(b ? b + 1 : p) : L"";
}
static bool isDesk(const wchar_t *c) { return !wcscmp(c, L"WorkerW") || !wcscmp(c, L"Progman"); }
static void checkFront() {
    static HWND last; static DWORD lastPid;
    static i64 gone = -1; HWND f = GetForegroundWindow(); DWORD pid = 0; if (f) GetWindowThreadProcessId(f, &pid);
    if (f) gone = -1; else { if (gone < 0) gone = now(); if (now() - gone < 1000) return; }      // 창이 바뀌는 짧은 순간에는 앞 창이 없다고 나온다. 화면이 잠기면 계속 없다
    if (f == last && pid == lastPid) return;
    last = f; lastPid = pid; g_front = g_desktop = false;
    if (!f || pid == GetCurrentProcessId()) return;
    wchar_t c[64] = L""; GetClassNameW(f, c, 64);
    g_desktop = isDesk(c);
    W e = exeOf(pid); if (e.empty()) return;
    g_front = isApp(e); if (g_front) g_frontName = e;
    static const wchar_t *SHELL[] = { L"explorer.exe", L"searchhost.exe", L"shellexperiencehost.exe", L"startmenuexperiencehost.exe", L"applicationframehost.exe" };
    bool sh = g_front; for (auto s : SHELL) sh |= e == s;
    if (!sh) g_other = e;
}
static void recheckFront() { W e = g_other; if (!e.empty() && isApp(e)) g_other.clear(); }

// ---- 그리는 도구 ----
enum { IN_PEN, IN_MOUSE, IN_BOTH };
static int g_input = IN_PEN;             // 설정값 "input". 체험판은 항상 마우스도 센다
static bool mouseOn() { return g_demo || g_input != IN_PEN; }
static bool penOn() { return g_demo || g_input != IN_MOUSE; }
static int idleNow() { return (int)(g_track.idle / 1000); }
static void setIdle(int s) { g_track.idle = s * 1000LL; setNum(L"idle", s); }         // 뗀 뒤 타이머가 계속 가는 시간. 설정값 "idle"(초)은 직접 고를 때만 저장한다
static bool noTablet() { return !mouseOn() && !g_tablet; }

// ---- 펜 입력 ----
// hid.dll은 시스템 폴더에서만 불러온다. 바로 연결하면 실행 파일 옆에 놓인 가짜 hid.dll이 먼저 실행될 수 있다
static decltype(&HidP_GetCaps) hidCaps; static decltype(&HidP_GetButtonCaps) hidButtons; static decltype(&HidP_GetUsages) hidUsages;
static bool loadHid() {
    HMODULE m = LoadLibraryExW(L"hid.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!m) return false;
    hidCaps = (decltype(hidCaps))(void *)GetProcAddress(m, "HidP_GetCaps"); hidButtons = (decltype(hidButtons))(void *)GetProcAddress(m, "HidP_GetButtonCaps"); hidUsages = (decltype(hidUsages))(void *)GetProcAddress(m, "HidP_GetUsages");
    return hidCaps && hidButtons && hidUsages;
}
struct Dev { HANDLE h; int kind; bool tip, wacom; std::vector<BYTE> pp; Motion m; i64 reports, hits; BYTE id[2]; DWORD len; bool exact; };     // kind 0 무시, 1 펜. reports부터는 테스트 결과 파일용
static std::vector<Dev> g_devs; static bool g_mouseDown, g_miniDrag; static i64 g_penSeen = -100000, g_exact = -100000, g_absMouse, g_presses, g_strokes;     // 뒤의 둘은 테스트 결과 파일용
static bool tabletVendor(DWORD v) {      // Wacom, Huion, UGEE와 XP-Pen, UC-Logic, Veikk
    return v == 0x056A || v == 0x256C || v == 0x28BD || v == 0x5543 || v == 0x2FEB;
}
static bool penKind(const RID_DEVICE_INFO &d) {
    if (d.dwType != RIM_TYPEHID) return false;
    if (d.hid.usUsagePage == 0x0D) return d.hid.usUsage == 1 || d.hid.usUsage == 2;      // 터치패드와 터치스크린 제외
    return d.hid.usUsagePage >= 0xFF00 && tabletVendor(d.hid.dwVendorId);
}
static bool info(HANDLE h, RID_DEVICE_INFO &d) { UINT s = d.cbSize = sizeof d; return h && (int)GetRawInputDeviceInfoW(h, RIDI_DEVICEINFO, &d, &s) > 0; }
static void listen(USHORT page, USHORT usage, DWORD fl) { RAWINPUTDEVICE r = { page, usage, RIDEV_INPUTSINK | RIDEV_DEVNOTIFY | fl, g_wnd }; RegisterRawInputDevices(&r, 1, sizeof r); }
static void scanDevices() {              // 이미 등록한 페이지는 다시 등록하지 않는다(다시 하면 도착 알림이 반복된다)
    static std::vector<USHORT> pages;
    if (pages.empty()) { pages.push_back(0x0D); listen(0x0D, 0, RIDEV_PAGEONLY); listen(1, 2, 0); }
    UINT n = 0; GetRawInputDeviceList(0, &n, sizeof(RAWINPUTDEVICELIST)); n += 8;
    std::vector<RAWINPUTDEVICELIST> l(n); UINT got = GetRawInputDeviceList(l.data(), &n, sizeof l[0]);
    if (got == (UINT)-1) return;
    g_tablet = false;
    for (UINT i = 0; i < got; i++) {
        RID_DEVICE_INFO d; if (!info(l[i].hDevice, d) || !penKind(d)) continue;
        g_tablet = true; USHORT pg = d.hid.usUsagePage;
        if (std::find(pages.begin(), pages.end(), pg) == pages.end()) { pages.push_back(pg); listen(pg, 0, RIDEV_PAGEONLY); }
    }
}
static Dev &device(HANDLE h) {
    for (auto &d : g_devs) if (d.h == h) return d;
    Dev d{}; d.h = h; d.m = Motion(); RID_DEVICE_INFO i; d.kind = info(h, i) && penKind(i); d.wacom = d.kind && i.hid.usUsagePage >= 0xFF00 && i.hid.dwVendorId == 0x056A;
    UINT s = 0;
    if (d.kind && hidUsages && !GetRawInputDeviceInfoW(h, RIDI_PREPARSEDDATA, 0, &s) && s) {
        d.pp.resize(s); HIDP_CAPS c;
        if ((int)GetRawInputDeviceInfoW(h, RIDI_PREPARSEDDATA, d.pp.data(), &s) > 0 && hidCaps((PHIDP_PREPARSED_DATA)d.pp.data(), &c) == HIDP_STATUS_SUCCESS && c.NumberInputButtonCaps) {
            std::vector<HIDP_BUTTON_CAPS> b(c.NumberInputButtonCaps); USHORT k = c.NumberInputButtonCaps;
            if (hidButtons(HidP_Input, b.data(), &k, (PHIDP_PREPARSED_DATA)d.pp.data()) == HIDP_STATUS_SUCCESS)
                for (int j = 0; j < k; j++) if (b[j].UsagePage == 0x0D) d.tip |= b[j].IsRange ? b[j].Range.UsageMin <= 0x42 && b[j].Range.UsageMax >= 0x42 : b[j].NotRange.Usage == 0x42;
        }
    }
    g_devs.push_back(d); return g_devs.back();
}
static void tick(); static void setMini(int pos); static void guideContact(const void *who, bool on, i64 t);
static void addTime(i64 ms) { if (ms > 0) { g_log.ms[g_day] += ms * (g_demo ? DEMO_SPEED : 1); g_dirty = true; } }
static void contact(const void *who, bool on) {       // 닿고 떨어지는 순간까지의 시간을 더하고, 바뀌면 화면도 바로 고친다
    i64 t = now(), late = (i64)(DWORD)(GetTickCount() - (DWORD)GetMessageTime());      // 화면을 그리느라 늦게 읽은 신호는 실제로 온 시각으로 되돌린다
    if (late > 20 && late < 2000) t -= late;
    if (g_miniDrag) on = false;            // 작은 시간 창을 옮기는 중
    if (on && !g_front) checkFront();      // 그림 프로그램으로 막 돌아와 긋는 첫 획도 놓치지 않는다
    guideContact(who, on, t);
    bool was = g_track.counting; if (on) g_penSeen = t;
    addTime(g_track.contact(who, on, t, g_front)); if (was != g_track.counting) tick();
}
static void onHid(Dev &d, BYTE *p, DWORD len) {
    d.reports++; d.len = len; if (len > 1) { d.id[0] = p[0]; d.id[1] = p[1]; }
    int wt = d.wacom ? wacomTip(p, len) : -1; const bool tipKnown = d.tip || wt >= 0;
    if (d.tip) {
        USAGE u[32]; ULONG n = 32;
        if (hidUsages(HidP_Input, 0x0D, 0, u, &n, (PHIDP_PREPARSED_DATA)d.pp.data(), (PCHAR)p, len) == HIDP_STATUS_SUCCESS)
            { wt = 0; for (ULONG k = 0; k < n; k++) if (u[k] == 0x42) wt = 1; }
    }
    if (wt >= 0) { d.exact = true; if (wt) { g_exact = now(); d.hits++; } contact(d.h, wt); }
    // 접촉을 정확히 아는 장치가 있으면 같은 펜을 움직임으로 또 세지 않는다
    else if (!tipKnown && now() - g_exact > 60000 && d.m.feed(p, len, now())) { d.hits++; contact(d.h, true); }
}
static bool onCanvas() {                 // 누른 곳이 그림 프로그램의 창 안쪽인지. 제목 표시줄, 메뉴, 기본 스크롤바, 창 테두리와 대화 상자는 그리기로 세지 않는다
    POINT p; GetCursorPos(&p); HWND w = WindowFromPoint(p), root = w ? GetAncestor(w, GA_ROOT) : 0; DWORD pid = 0; if (!root) return false;
    GetWindowThreadProcessId(w, &pid); if (pid == GetCurrentProcessId()) return root == g_guide;
    wchar_t c[16] = L""; GetClassNameW(root, c, 16); if (!wcscmp(c, L"#32768") || !wcscmp(c, L"#32770") || !isApp(exeOf(pid))) return false;
    DWORD_PTR at = HTCLIENT; if (!SendMessageTimeoutW(w, WM_NCHITTEST, 0, MAKELPARAM(p.x, p.y), SMTO_BLOCK | SMTO_ABORTIFHUNG, 50, &at)) return true;
    return (LRESULT)at <= HTCLIENT;
}
static void onMouse(const RAWMOUSE &m, bool (*canvas)() = onCanvas) {
    // 일부 드라이버는 펜을 "절대 좌표 마우스"로 보낸다. 그런 신호는 펜만 고른 때에도 센다
    const bool abs = m.usFlags & MOUSE_MOVE_ABSOLUTE, pen = abs && g_tablet; if (abs) g_absMouse++;
    if (!mouseOn() && !pen) return;
    const bool was = g_mouseDown; if (!was && !m.usButtonFlags) return;                  // 누르지 않고 움직이는 신호가 대부분이라 바로 끝낸다
    const bool swap = m.usButtonFlags && GetSystemMetrics(SM_SWAPBUTTON);                 // 왼손잡이 설정이면 오른쪽 버튼이 그리는 버튼이다
    if (m.usButtonFlags & (swap ? RI_MOUSE_RIGHT_BUTTON_DOWN : RI_MOUSE_LEFT_BUTTON_DOWN)) { g_mouseDown = pen || canvas(); g_presses++; g_strokes += g_mouseDown; }
    if (m.usButtonFlags & (swap ? RI_MOUSE_RIGHT_BUTTON_UP : RI_MOUSE_LEFT_BUTTON_UP)) g_mouseDown = false;
    if (g_mouseDown ? m.lLastX || m.lLastY : was) contact(&g_mouseDown, g_mouseDown);        // 누른 채 움직일 때와 뗄 때만
}
static void setInput(int v) { g_mouseDown = false; contact(&g_mouseDown, false); g_input = v; setNum(L"input", v); if (!penOn()) for (auto &d : g_devs) contact(d.h, false); }
static void onInput(HRAWINPUT hi) {
    static std::vector<BYTE> buf(1024); UINT s = (UINT)buf.size(), n = GetRawInputData(hi, RID_INPUT, buf.data(), &s, sizeof(RAWINPUTHEADER));
    if (n == (UINT)-1 && s > buf.size()) { buf.resize(s); n = GetRawInputData(hi, RID_INPUT, buf.data(), &s, sizeof(RAWINPUTHEADER)); }      // 거의 모든 신호는 한 번에 읽힌다
    if (n == (UINT)-1 || n < sizeof(RAWINPUTHEADER)) return;
    RAWINPUT *r = (RAWINPUT *)buf.data();
    if (r->header.dwType == RIM_TYPEMOUSE) {
        onMouse(r->data.mouse);
    } else if (r->header.dwType == RIM_TYPEHID && penOn()) {
        Dev &d = device(r->header.hDevice); if (!d.kind) return;
        for (DWORD i = 0; i < r->data.hid.dwCount; i++) onHid(d, r->data.hid.bRawData + (size_t)i * r->data.hid.dwSizeHid, r->data.hid.dwSizeHid);
    }
}

// ---- 그리기 도구 ----
static PrivateFontCollection *g_fonts; static FontFamily *g_med, *g_bold;
static Color BG, LINE, HOV, PALE, EDGE, OFF, INK, TX, SUB, ACC, ONACC, ACCHOT, ACCTX, BARS, BARHOT, TIPBG, RED; static const Color WHITE(255, 255, 255, 255);      // 뜻은 theme.h의 Palette
static int g_theme, g_clear, g_look; static bool g_dark;      // 색 테마(설정값 "theme"), 창 투명도 %(설정값 "clear"), 모습이 바뀔 때마다 늘어나는 번호, 어두운 모드인지
const int CLEAR_MAX = 70;                // 이보다 투명하면 창을 찾기 어렵다
static BYTE winAlpha() { return (BYTE)(255 * (100 - g_clear) / 100); }
static bool systemDark() { DWORD v = 1, s = sizeof v; return !RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, 0, &v, &s) && !v; }
static int pickTheme(DWORD v) { return v < THEME_N ? (int)v : THEME_SYSTEM; }
static void setColors() {
    const Palette p = palette(g_theme, g_dark); auto c = [](Rgb v) { return Color(255, (BYTE)v.r, (BYTE)v.g, (BYTE)v.b); }; g_look++;
    BG = c(p.bg); LINE = c(p.fill); HOV = c(p.hov); PALE = c(p.pale); EDGE = c(p.edge); OFF = c(p.off); INK = c(p.ink); TX = c(p.tx); SUB = c(p.sub); ACC = c(p.acc); ONACC = c(p.onAcc); ACCHOT = c(p.accHot); ACCTX = c(p.accTx); BARS = c(p.bar); BARHOT = c(p.barHot); TIPBG = c(p.tip); RED = c(p.red);
}
static Color fade(Color c, float a) { return Color((BYTE)(c.GetA() * clamp01(a)), c.GetR(), c.GetG(), c.GetB()); }
static void loadFonts() {
    g_fonts = new PrivateFontCollection;
    for (int id = 101; id <= 102; id++) {
        HRSRC r = FindResourceW(0, MAKEINTRESOURCEW(id), (LPCWSTR)RT_RCDATA); if (r) g_fonts->AddMemoryFont(LockResource(LoadResource(0, r)), SizeofResource(0, r));
    }
    g_med = new FontFamily(L"DrawTime Medium", g_fonts); g_bold = new FontFamily(L"DrawTime Bold", g_fonts);
    if (!g_med->IsAvailable()) g_med = new FontFamily(L"Malgun Gothic");
    if (!g_bold->IsAvailable()) g_bold = new FontFamily(L"Malgun Gothic");
}
struct Canvas {                          // 좌표는 96dpi 기준. 창 크기에 맞춰 확대된다
    HDC dc; HBITMAP bm; HGDIOBJ old; void *bits; Bitmap *img; Graphics *g; int w, h;
    Canvas(float lw, float lh) {
        w = (int)ceil(lw * g_scale - .01f); h = (int)ceil(lh * g_scale - .01f);      // 곱하고 나누며 생긴 오차로 1픽셀 커지지 않게 한다
        BITMAPINFO b{}; b.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
        dc = CreateCompatibleDC(0); bm = CreateDIBSection(dc, &b, DIB_RGB_COLORS, &bits, 0, 0); old = SelectObject(dc, bm);
        img = new Bitmap(w, h, w * 4, PixelFormat32bppPARGB, (BYTE *)bits); g = new Graphics(img);
        g->SetSmoothingMode(SmoothingModeAntiAlias); g->SetTextRenderingHint(TextRenderingHintAntiAlias); g->SetPixelOffsetMode(PixelOffsetModeHalf);
        g->ScaleTransform(g_scale, g_scale);
    }
    ~Canvas() { delete g; delete img; SelectObject(dc, old); DeleteObject(bm); DeleteDC(dc); }
    void show(HWND wnd, POINT at, BYTE alpha = 255, const RECT *dirty = 0) {      // dirty: 바뀐 곳만 창에 옮긴다
        g->Flush(FlushIntentionSync); SIZE s = { w, h }; POINT z = { 0, 0 }; BLENDFUNCTION f = { AC_SRC_OVER, 0, alpha, AC_SRC_ALPHA };
        if (dirty) { UPDATELAYEREDWINDOWINFO u{}; u.cbSize = sizeof u; u.pptDst = &at; u.psize = &s; u.hdcSrc = dc; u.pptSrc = &z; u.pblend = &f; u.dwFlags = ULW_ALPHA; u.prcDirty = dirty; if (UpdateLayeredWindowIndirect(wnd, &u)) return; }
        UpdateLayeredWindow(wnd, 0, &at, &s, dc, &z, 0, &f, ULW_ALPHA);
    }
};
static void rrect(GraphicsPath &p, float x, float y, float w, float h, float r, bool squareBottom = false) {
    r = min(r, min(w, h) / 2); float d = 2 * r; if (r < .1f) { p.AddRectangle(RectF(x, y, w, h)); return; }
    p.AddArc(x, y, d, d, 180, 90); p.AddArc(x + w - d, y, d, d, 270, 90);
    if (squareBottom) p.AddLine(x + w, y + h, x, y + h); else { p.AddArc(x + w - d, y + h - d, d, d, 0, 90); p.AddArc(x, y + h - d, d, d, 90, 90); }
    p.CloseFigure();
}
static void box(Graphics &g, float x, float y, float w, float h, float r, Color c, bool sq = false) { if (w <= 0 || h <= 0) return; GraphicsPath p; rrect(p, x, y, w, h, r, sq); SolidBrush b(c); g.FillPath(&b, &p); }
const i64 FLASH_MS = 380;                // 누른 버튼에 강조색이 번쩍였다가 사라지는 시간
static void flash(Graphics &g, RectF r, float rad, i64 since) { float p = prog(since, FLASH_MS); if (p < 1) { Color c = fade(ACCTX, .45f * (1 - ease(p))); box(g, r.X, r.Y, r.Width, r.Height, rad, c); } }
static const Font &fontOf(FontFamily *f, float px) {      // 글꼴은 만드는 비용이 커서 한 번 만든 것을 계속 쓴다. 크기는 열 가지 남짓이다
    struct E { FontFamily *f; float px; Font *o; }; static std::vector<E> all; for (auto &e : all) if (e.f == f && e.px == px) return *e.o;
    all.push_back({ f, px, new Font(f, px, FontStyleRegular, UnitPixel) }); return *all.back().o;
}
static const StringFormat &textFmt() {
    static StringFormat *f; if (!f) { f = new StringFormat(StringFormat::GenericTypographic()); f->SetFormatFlags(f->GetFormatFlags() | StringFormatFlagsMeasureTrailingSpaces | StringFormatFlagsNoWrap); } return *f;
}
static float textW(Graphics &g, const W &s, FontFamily *f, float px) {
    RectF r; g.MeasureString(s.c_str(), (INT)s.size(), &fontOf(f, px), PointF(0, 0), &textFmt(), &r); return r.Width;
}
static void text(Graphics &g, const W &s, FontFamily *f, float px, float x, float y, Color c, int align = 0) {   // align 0 왼쪽, 1 가운데, 2 오른쪽
    if (align) { float w = textW(g, s, f, px); x -= align == 1 ? w / 2 : w; }
    SolidBrush b(c); g.DrawString(s.c_str(), (INT)s.size(), &fontOf(f, px), PointF(x, y), &textFmt(), &b);
}
static std::vector<W> wrap(Graphics &g, const W &s, FontFamily *f, float px, float w) {    // 한국어는 띄어쓰기에서만 줄을 바꾼다
    std::vector<W> out; W line;
    for (size_t p = 0; p < s.size();) {
        size_t e = s.find(L' ', p); if (e == W::npos) e = s.size();
        W word = s.substr(p, e - p), t = line.empty() ? word : line + L" " + word;
        if (!line.empty() && textW(g, t, f, px) > w) { out.push_back(line); line = word; } else line = t;
        p = e + 1;
    }
    if (!line.empty()) out.push_back(line);
    return out;
}

// ---- 위젯 ----
// 창 크기에 맞춰 배치와 확대율을 정한다. 세로로 길면 한 줄, 가로로 넓으면 두 칸(왼쪽 시간, 오른쪽 그래프와 명언). 남는 자리는 그래프가 쓴다
const float MG = 20, PAD = 24, QUOTE_H = 128, CAP = 22, CLK = 26, TOP = CAP + CLK, BOX_H = 82, SEC = 10, P_W = 320, P_H = 630, W_W = 640, W_H = 370, Z_MIN = .7f, Z_MAX = 2;      // CAP: 창 버튼 줄, CLK: 현재 시각 줄, BOX_H: 주와 달 칸의 높이, SEC: 그래프 테두리 안쪽 여백
struct Layout { float z, mg, w, h, in, x1, box, sec, by0, by1, quote; };       // 확대율, 그림자 여백, 카드 크기, 한 칸의 폭, 그래프 칸의 왼쪽, 주와 달, 그래프 테두리의 위, 막대의 위아래, 명언
static SIZE g_size; static bool g_max; static Layout L;                    // g_size: 그림자까지 포함한 창 크기(픽셀)
static void layout() {
    float mg = g_max ? 0 : MG, w = g_size.cx / g_scale, h = g_size.cy / g_scale, zp = min(w / (P_W + 2 * mg), h / (P_H + 2 * mg)), zw = min(w / (W_W + 2 * mg), h / (W_H + 2 * mg)), z = min(Z_MAX, max(zp, zw)); bool wide = zw > zp;
    L.z = z; L.mg = mg; L.w = w / z - 2 * mg; L.h = h / z - 2 * mg; L.in = wide ? (L.w - 2 * PAD - 32) / 2 : L.w - 2 * PAD; L.x1 = wide ? PAD + L.in + 32 : PAD;
    L.quote = L.h - PAD - QUOTE_H; L.box = wide ? L.h - PAD - BOX_H : 154 + TOP; L.sec = wide ? 42.f : L.box + BOX_H + 12; L.by0 = L.sec + 36; L.by1 = L.quote - 12 - 40;
}
static bool g_month; static int g_quote, g_skip, g_quoteMin = QUOTE_DEF; static i64 g_quoteT = -10000;
static Hit g_press; static i64 g_pressT = -10000;      // 방금 누른 단추
static i64 g_intro, g_chart, g_roll = -10000; static W g_heroCur, g_heroPrev; static Hit g_hot; static int g_hotBar = -1; static bool g_hover;
static void setQuoteMin(int m) { g_quoteMin = m; setNum(L"quoteMin", m); }      // 설정값 "quoteMin"(분)은 직접 고를 때만 저장한다
static float winW() { return L.w + 2 * L.mg; }
static float winH() { return L.h + 2 * L.mg; }
static int bars() { return g_month ? monthDays(g_day) : 7; }
static int firstDay() { return g_month ? monthStart(g_day) : weekStart(g_day); }
static void barRect(int i, float &x, float &w) { float slot = (L.in - 2 * SEC) / bars(); w = g_month ? slot - 2 : min(64.f, slot - 4); x = L.x1 + SEC + slot * i + (slot - w) / 2; }

static const wchar_t *QUOTE_HINT = L"누르면 명언이 바뀝니다";
static void drawTabletIcon(Graphics &g, float cx, float cy, Color c) {
    GraphicsPath p; rrect(p, cx - 34, cy - 20, 60, 42, 7); Pen n(c, 3); n.SetStartCap(LineCapRound); n.SetEndCap(LineCapRound); g.DrawPath(&n, &p); box(g, cx - 27, cy - 5, 4, 12, 2, c);
    PointF v[4] = { PointF(cx - 12, cy + 9), PointF(cx - 4, cy - 1), PointF(cx + 1, cy + 8), PointF(cx + 9, cy + 1) }; g.DrawCurve(&n, v, 4); Pen t(c, 5); t.SetStartCap(LineCapRound); t.SetEndCap(LineCapTriangle); g.DrawLine(&t, cx + 34, cy - 28, cx + 13, cy - 3);
}
static void drawGear(Graphics &g, float cx, float cy, Color c) {
    Pen ring(c, 2.2f), tooth(c, 2.6f); g.DrawEllipse(&ring, cx - 4.4f, cy - 4.4f, 8.8f, 8.8f);
    for (int i = 0; i < 8; i++) { float a = i * PI_F / 4, x = cosf(a), y = sinf(a); g.DrawLine(&tooth, cx + x * 5, cy + y * 5, cx + x * 7.6f, cy + y * 7.6f); }
}
static W hero(i64 ms) { return hm(ms / 60000 * 60000); }      // 초는 옆에 따로 적는다
static void drawCard(Graphics &g) {
    if (!L.mg) { g.Clear(BG); return; }                 // 최대화하면 그림자와 둥근 모서리가 없다
    for (int i = 10; i > 0; i--) box(g, MG - i * 1.5f, MG - i * 1.5f + 5, L.w + i * 3.f, L.h + i * 3.f, 24 + i * 1.5f, Color(3, 20, 30, 50));
    box(g, MG, MG, L.w, L.h, 24, BG);
}
static int g_update;                     // 새 버전 번호. 0이면 없음
static W updateName() { return L"v" + std::to_wstring(g_update); }
static float g_updateW;                  // 새 버전 단추의 폭
const float BTN = 34;                    // 창 버튼 한 칸의 폭
static float btnX(int i) { return L.w - (L.mg ? 12 : 0) - BTN * (3 - i); }
static void drawCaption(Graphics &g) {   // 최소화, 최대화, 닫기
    if (g_update) {                      // 새 버전이 있으면 이름 자리에 다운로드 페이지를 여는 단추를 둔다
        W s = L"새 버전 " + updateName() + L" 받기"; g_updateW = textW(g, s, g_med, 12) + 20; bool hot = g_hot == H_UPDATE;
        box(g, PAD - 6, 9, g_updateW, 24, 12, hot ? ACC : PALE); text(g, s, g_med, 12, PAD + 4, 13, hot ? ONACC : ACCTX); if (g_press == H_UPDATE) flash(g, RectF(PAD - 6, 9, g_updateW, 24), 12, g_pressT);
    } else text(g, L"Drawing_Time", g_med, 11, PAD, 14, SUB);
    for (int i = 0; i < 3; i++) {
        float x = btnX(i), cx = floorf(x + BTN / 2), cy = 21; bool hot = g_hot == H_MIN + i; if (hot) box(g, x + 1, 7, BTN - 2, 28, 8, i == 2 ? Color(255, 232, 17, 35) : LINE);
        if (g_press == H_MIN + i) flash(g, RectF(x + 1, 7, BTN - 2, 28), 8, g_pressT);
        Pen p(hot && i == 2 ? WHITE : TX, 1.2f);
        if (i == 0) g.DrawLine(&p, cx - 5, cy, cx + 5, cy);
        else if (i == 2) { g.DrawLine(&p, cx - 5, cy - 5, cx + 5, cy + 5); g.DrawLine(&p, cx + 5, cy - 5, cx - 5, cy + 5); }
        else if (!g_max) { GraphicsPath q; rrect(q, cx - 5, cy - 5, 10, 10, 2); g.DrawPath(&p, &q); }
        else { GraphicsPath q; rrect(q, cx - 5, cy - 3, 8, 8, 2); g.DrawPath(&p, &q); PointF v[5] = { PointF(cx - 2.5f, cy - 5), PointF(cx + 3, cy - 5), PointF(cx + 5, cy - 3.2f), PointF(cx + 5, cy + 2.5f), PointF(cx + 5, cy + 2.6f) }; g.DrawLines(&p, v, 5); }
    }
}
const float TOP_Y = 19 + CAP, CLOCK_H = 21, CLOCK_W = 78, TOP_H = 126;      // 현재 시각 줄의 위와 높이, 시, 분, 초 숫자의 폭. 그 줄 아래의 TOP_H는 그리는 동안 바뀌는 곳(상태, 오늘 시간, 다음 목표)
enum Part { ALL, TOP_ONLY, CLOCK_ONLY };
static W g_date, g_clock;                // 화면에 보이는 현재 날짜와 시각
static i64 updateClock() {               // 바꾸고, 다음 초까지 남은 시간(ms)을 돌려준다
    SYSTEMTIME t; GetLocalTime(&t); wchar_t b[48]; swprintf(b, 48, L"%d년 %d월 %d일 %lc요일", t.wYear, t.wMonth, t.wDay, L"일월화수목금토"[t.wDayOfWeek % 7]); g_date = b; swprintf(b, 48, L"%02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond); g_clock = b; return 1000 - t.wMilliseconds;
}
static void drawClock(Graphics &g, bool date) {     // 숫자마다 같은 폭을 써서 초가 바뀌어도 흔들리지 않는다
    float cw = textW(g, L"0", g_bold, 15), x = PAD + L.in - 6 * cw - 2 * 6; if (date) { text(g, L"지금", g_med, 12, PAD, TOP_Y + 3, SUB); text(g, g_date, g_med, 13, PAD + 28, TOP_Y + 2, TX); }
    for (wchar_t c : g_clock) { float w = c == L':' ? 6 : cw; text(g, W(1, c), g_bold, 15, x + w / 2, TOP_Y + (c == L':' ? 0.f : 1.f), INK, 1); x += w; }
}
static W md(int day, const wchar_t *f) { int y, m, d; civil(day, y, m, d); wchar_t b[32]; swprintf(b, 32, f, m, d); return b; }
static W weekText(int day) { int a = weekStart(day); return md(a, L"%d월 %d일") + L"~" + md(a + 6, L"%d월 %d일"); }
static W monthText(int day) { int y, m, d; civil(day, y, m, d); return std::to_wstring(y) + L"년 " + std::to_wstring(m) + L"월"; }
static const wchar_t *FUTURE = L"미래";      // 아직 오지 않은 날
static void drawFuture(Graphics &g, float a) {      // 한 달은 막대가 좁아 오지 않은 날을 한데 묶어 적고, 그 구간의 바닥선을 빨갛게 한다. 하루나 이틀만 남아 좁으면 세로로 적는다
    const int from = g_day + 1 - firstDay(), n = bars(); if (from >= n) return; float x0, x1, w; barRect(from, x0, w); barRect(n - 1, x1, w); x1 += w;
    { Pen p(RED, 1.6f); g.DrawLine(&p, x0, L.by1 + .5f, x1, L.by1 + .5f); } const float cx = (x0 + x1) / 2; const Color c = fade(RED, a);
    if (x1 - x0 >= textW(g, FUTURE, g_med, 11)) text(g, FUTURE, g_med, 11, cx, L.by1 - 16, c, 1); else for (int k = 0; k < 2; k++) text(g, W(1, FUTURE[k]), g_med, 11, cx, L.by1 - 29 + k * 13, c, 1);
}
static void drawBar(Graphics &g, int i, i64 mx, float a) {      // 막대 하나와 그 안의 시간. 막대가 낮아 글자가 안 들어가면 바로 위에 적는다
    const int day = firstDay() + i; const i64 v = g_log.day(day); const bool td = day == g_day; float bx, bw; barRect(i, bx, bw); const float h = v ? max(3.f, (L.by1 - L.by0) * v / mx) * a : 0;
    box(g, bx, L.by1 - h, bw, h, min(5.f, bw / 2), td ? g_hotBar == i ? ACCHOT : ACC : g_hotBar == i ? BARHOT : BARS, true); if (g_month) return;
    const float px = 11, line = 13; if (day > g_day) { text(g, FUTURE, g_med, px, bx + bw / 2, L.by1 - h - line - 3, fade(RED, a), 1); return; }
    i64 m = v / 60000; std::vector<W> t; if (m < 60 || textW(g, hm(v), g_med, px) <= bw - 6) t.push_back(hm(v)); else { t.push_back(hm(m / 60 * 3600000)); if (m % 60) t.push_back(hm(m % 60 * 60000)); }
    const float th = t.size() * line; const bool in = h >= th + 9; float y = in ? L.by1 - h + 5 : L.by1 - h - th - 3; for (auto &s : t) { text(g, s, g_med, px, bx + bw / 2, y, fade(in && td ? ONACC : INK, a), 1); y += line; }
}
static bool closeQuits() { return getNum(L"closeQuit", 0) != 0; }      // X를 누르면 완전히 끄는지. 기본은 백그라운드에 남는다. 설정값 "closeQuit"은 직접 바꿀 때만 저장한다
static const wchar_t *closeHint() { return closeQuits() ? L"닫으면 프로그램이 완전히 꺼집니다" : L"닫아도 백그라운드에서 계속 잽니다"; }
static void drawWidget(Graphics &g, Part part = ALL) {     // drawCard 위에 그린다. 그 밖에는 초마다 바뀌는 곳만
    i64 t = now(); float in = ease(prog(g_intro, 900)); g.TranslateTransform(L.mg, L.mg); if (part == ALL) drawCaption(g); if (part != TOP_ONLY) drawClock(g, part == ALL); if (part == CLOCK_ONLY) return;
    i64 td = g_log.day(g_day);
    // 제목과 상태
    text(g, g_demo ? L"체험 모드, 60배속" : L"오늘 그림 그린 시간", g_med, 14, PAD, 23 + TOP, SUB);
    bool on = g_track.counting; W st = saveBad() ? L"저장 안 됨" : on ? L"그리는 중" : t - g_penSeen < 2000 && !g_front ? L"그림 프로그램 밖" : noTablet() ? L"태블릿 없음" : L"쉬는 중";
    const float R = PAD + L.in - 26; float sw = textW(g, st, g_med, 12); text(g, st, g_med, 12, R - sw, 24 + TOP, SUB);
    { SolidBrush b(on ? ACC : OFF); g.FillEllipse(&b, R - sw - 13, 28.f + TOP, 7.f, 7.f); }
    drawGear(g, PAD + L.in - 7, 31.5f + TOP, g_hot == H_GEAR ? INK : SUB); if (g_press == H_GEAR) flash(g, RectF(PAD + L.in - 18, 20.5f + TOP, 22, 22), 11, g_pressT);
    // 오늘 시간: 바뀐 숫자만 위로 굴러 올라간다
    W cur = hero((i64)(td * in)); float x = PAD, y = 46 + TOP, rp = in < 1 ? 1 : ease(prog(g_roll, 320)), cell = textW(g, L"0", g_bold, 40);
    for (size_t i = 0; i < cur.size(); i++) {
        wchar_t c = cur[i]; bool num = c >= L'0' && c <= L'9'; float px = num ? 40 : 28, w = num ? cell : c == L' ' ? 8 : textW(g, W(1, c), g_bold, px); float yy = num ? y : y + 11;
        bool roll = num && rp < 1 && g_heroPrev.size() == cur.size() && g_heroPrev[i] != c;
        if (roll) {
            GraphicsState gs = g.Save(); g.SetClip(RectF(x - 2, y + 2, w + 4, 46));
            text(g, W(1, g_heroPrev[i]), g_bold, px, x + w / 2, yy - 44 * rp, fade(INK, 1 - rp), 1); text(g, W(1, c), g_bold, px, x + w / 2, yy + 44 * (1 - rp), INK, 1); g.Restore(gs);
        } else if (c != L' ') text(g, W(1, c), g_bold, px, num ? x + w / 2 : x + 1, yy, INK, num ? 1 : 0);
        x += w + (num ? 0 : 2);
    }
    { wchar_t s[8]; swprintf(s, 8, L"%02d", (int)((i64)(td * in) / 1000 % 60)); float cw = textW(g, L"0", g_med, 18); x += 6;
      text(g, W(1, s[0]), g_med, 18, x + cw / 2, y + 21, SUB, 1); text(g, W(1, s[1]), g_med, 18, x + cw * 1.5f, y + 21, SUB, 1); text(g, L"초", g_med, 14, x + cw * 2 + 1, y + 24, SUB); }
    // 다음 목표
    box(g, PAD, 108 + TOP, L.in, 8, 4, PALE); float f = (float)(td % GOAL_MS) / GOAL_MS * in; if (f > 0) box(g, PAD, 108 + TOP, max(8.f, L.in * f), 8, 4, ACC);
    i64 left = GOAL_MS - td % GOAL_MS;
    if (noTablet()) text(g, L"마우스로 그리면 톱니바퀴에서 [마우스] 선택", g_med, 12, PAD, 124 + TOP, SUB);
    else text(g, hm((td / GOAL_MS + 1) * GOAL_MS) + L" 목표까지 " + (left < 60000 ? W(L"1분 미만") : hm((left + 59999) / 60000 * 60000)), g_med, 12, PAD, 124 + TOP, SUB);
    if (part != ALL) return;
    // 주와 달. 어느 주, 어느 달인지도 적는다
    for (int k = 0; k < 2; k++) {
        float bx = PAD + k * (L.in + 8) / 2, bw = (L.in - 8) / 2; bool sel = (k == 1) == g_month, hot = g_hot == (k ? H_MONTH : H_WEEK);
        box(g, bx, L.box, bw, BOX_H, 16, sel ? PALE : hot ? HOV : LINE); if (g_press == (k ? H_MONTH : H_WEEK)) flash(g, RectF(bx, L.box, bw, BOX_H), 16, g_pressT);
        text(g, k ? L"이번 달" : L"이번 주", g_med, 12, bx + 12, L.box + 10, sel ? ACCTX : SUB); text(g, k ? monthText(g_day) : weekText(g_day), g_med, 11, bx + 12, L.box + 28, TX); text(g, hm((i64)((k ? g_log.month(g_day) : g_log.week(g_day)) * in)), g_bold, 17, bx + 12, L.box + 48, INK);
    }
    // 그래프. 다른 칸과 섞이지 않게 테두리를 두른다
    { GraphicsPath p; rrect(p, L.x1 + .6f, L.sec + .6f, L.in - 1.2f, L.quote - 12 - L.sec - 1.2f, 16); Pen n(EDGE, 1.2f); g.DrawPath(&n, &p); }
    int n = bars(), d0 = firstDay(); i64 mx = 60 * 60000; for (int i = 0; i < n; i++) mx = max(mx, g_log.day(d0 + i));
    text(g, g_month ? L"날짜별 그림 그린 시간" : L"요일별 그림 그린 시간", g_med, 12, L.x1 + SEC + 4, L.sec + 10, SUB);
    if (g_month) { int d = g_hotBar >= 0 ? d0 + g_hotBar : g_day; const bool fu = d > g_day; text(g, std::to_wstring(d - d0 + 1) + L"일 " + (fu ? W(FUTURE) : hm(g_log.day(d))), g_med, 12, L.x1 + L.in - SEC - 4, L.sec + 10, fu ? RED : INK, 2); }      // 한 달은 막대가 좁아 가리킨 날(없으면 오늘)만 적는다
    { Pen p(EDGE, 1); g.DrawLine(&p, L.x1 + SEC, L.by1 + .5f, L.x1 + L.in - SEC, L.by1 + .5f); }
    for (int i = 0; i < n; i++) {
        float bx, bw; barRect(i, bx, bw); bool td2 = d0 + i == g_day; drawBar(g, i, mx, ease(clamp01((float)(t - g_chart - i * (g_month ? 12 : 45)) / 550))); int yy, mm, dd; civil(d0 + i, yy, mm, dd); const float cx = bx + bw / 2;
        if (!g_month) { text(g, W(1, L"월화수목금토일"[i]), td2 ? g_bold : g_med, 12, cx, L.by1 + 5, td2 ? ACCTX : TX, 1); text(g, md(d0 + i, L"%d/%d"), td2 ? g_bold : g_med, 11, cx, L.by1 + 21, td2 ? ACCTX : SUB, 1); }
        else if (dd == 1 || dd % 5 == 0) text(g, std::to_wstring(dd), g_med, 11, cx, L.by1 + 10, td2 ? INK : SUB, 1);
    }
    if (g_month) drawFuture(g, ease(clamp01((float)(t - g_chart - 300) / 550)));
    // 명언
    box(g, L.x1, L.quote, L.in, QUOTE_H, 16, g_hot == H_QUOTE ? HOV : LINE); if (g_press == H_QUOTE) flash(g, RectF(L.x1, L.quote, L.in, QUOTE_H), 16, g_pressT); const Quote &q = QUOTES[g_quote]; float a = ease(prog(g_quoteT, 500));
    auto l = wrap(g, q.text, g_med, 14, L.in - 32); for (size_t i = 0; i < l.size(); i++) text(g, l[i], g_med, 14, L.x1 + 16, L.quote + 14 + i * 21 + 6 * (1 - a), fade(INK, a));
    text(g, q.who, g_med, 11, L.x1 + 16, L.quote + QUOTE_H - 44, fade(SUB, a)); text(g, QUOTE_HINT, g_med, 11, L.x1 + L.in - 16, L.quote + QUOTE_H - 24, ACCTX, 2);
    if (g_hot == H_CLOSE) {              // X에 마우스를 올리면 누르기 전에 어느 쪽인지 알린다
        const W s = closeHint(); const float w = textW(g, s, g_med, 12) + 24, x = L.w - (L.mg ? 12 : 4) - w; box(g, x, 39, w, 28, 9, TIPBG); text(g, s, g_med, 12, x + 12, 45, WHITE);
    }
}
static Hit hitTest(float x, float y, int &bar) {
    x -= L.mg; y -= L.mg; bar = -1; const float r = PAD + L.in; auto in = [](float v, float a, float b) { return v >= a && v < b; };
    if (in(y, 7, 35)) for (int i = 0; i < 3; i++) if (in(x, btnX(i), btnX(i) + BTN)) return (Hit)(H_MIN + i);
    if (g_update && in(y, 9, 33) && in(x, PAD - 6, PAD - 6 + g_updateW)) return H_UPDATE;
    if (in(y, 19 + TOP, 45 + TOP) && in(x, r - 22, r + 12)) return H_GEAR;
    if (in(y, L.box, L.box + BOX_H) && in(x, PAD, r)) return x < PAD + L.in / 2 ? H_WEEK : H_MONTH;
    if (in(y, L.sec, L.quote - 12) && in(x, L.x1 + SEC, L.x1 + L.in - SEC)) { bar = min(bars() - 1, (int)((x - L.x1 - SEC) / ((L.in - 2 * SEC) / bars()))); return H_BAR; }
    return in(y, L.quote, L.quote + QUOTE_H) && in(x, L.x1, L.x1 + L.in) ? H_QUOTE : H_NONE;
}
static POINT g_pos;
static bool g_hidden;                     // 최소화했거나 닫아 알림 영역에만 있는 상태. 시간은 계속 잰다
static int barH() { i64 mx = 60 * 60000; for (int i = 0, n = bars(), d = firstDay(); i < n; i++) mx = max(mx, g_log.day(d + i)); return (int)((L.by1 - L.by0) * L.z * g_scale * 4 * g_log.day(g_day) / mx); }      // 오늘 막대의 높이(1/4픽셀 단위)
static Canvas *g_view, *g_card;           // 지금 창에 보이는 그림, 그림자와 카드 바탕(전체를 거듭 그리는 동안만 둔다)
static void dropCard() { delete g_card; g_card = 0; }
static void paint(bool full = true, bool clockOnly = false) {     // full이 아니면 초마다 바뀌는 곳만, clockOnly면 그중 현재 시각만 고친다. 그 밖의 곳에 바뀐 것이 있으면 전체를 그린다
    if (g_hidden) { delete g_view; g_view = 0; dropCard(); return; }
    static SIZE cs; static bool cm; static int look; static i64 rest[7]; if (look != g_look) { look = g_look; dropCard(); full = true; } float keep = g_scale; g_scale *= L.z;
    if (cs.cx != g_size.cx || cs.cy != g_size.cy || cm != g_max || !g_view) {          
        delete g_view; dropCard(); g_view = new Canvas(winW(), winH()); full = true; cs = g_size; cm = g_max;
    }
    g_scale = keep; const i64 now7[7] = { shownTime(g_log.week(g_day)), shownTime(g_log.month(g_day)), shownTime(g_log.day(g_day)), barH(), g_hot * 100 + g_hotBar, g_day * 2 + g_month, g_quote }; g_scale *= L.z;
    if (g_hot == H_CLOSE) full = true;      // X의 안내가 현재 시각 줄을 덮으므로 부분만 고치면 지워진다
    if (memcmp(rest, now7, sizeof rest)) { memcpy(rest, now7, sizeof rest); full = true; }
    if (full && !g_card && !g_max) { g_card = new Canvas(winW(), winH()); drawCard(*g_card->g); g_card->g->Flush(FlushIntentionSync); }      // 최대화하면 한 가지 색뿐이라 필요 없다
    Canvas &c = *g_view; RECT r = { 0, 0, c.w, c.h };
    if (!full) { const float right = L.mg + PAD + L.in, x = clockOnly ? right - CLOCK_W : L.mg + 4, y = L.mg + TOP_Y + (clockOnly ? 0 : CLK), h = clockOnly ? CLOCK_H : TOP_H; r = { (LONG)(x * g_scale), (LONG)(y * g_scale), min((LONG)c.w, (LONG)((right + 8) * g_scale)), min((LONG)c.h, (LONG)((y + h) * g_scale)) }; }
    c.g->Flush(FlushIntentionSync); const DWORD bg = BG.GetValue();
    for (LONG y = r.top; y < r.bottom; y++) { size_t at = ((size_t)y * c.w + r.left) * 4, n = (size_t)(r.right - r.left) * 4; if (full && g_card) memcpy((BYTE *)c.bits + at, (BYTE *)g_card->bits + at, n); else std::fill_n((DWORD *)((BYTE *)c.bits + at), n / 4, bg); }
    GraphicsState gs = c.g->Save(); if (!full) { c.g->ResetTransform(); c.g->SetClip(Rect(r.left, r.top, r.right - r.left, r.bottom - r.top)); c.g->ScaleTransform(g_scale, g_scale); }
    drawWidget(*c.g, full ? ALL : clockOnly ? CLOCK_ONLY : TOP_ONLY); c.g->Restore(gs); c.show(g_wnd, g_pos, winAlpha(), full ? 0 : &r); g_scale = keep;
}
static RECT workAt(RECT r) { MONITORINFO m; m.cbSize = sizeof m; GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &m); return m.rcWork; }
static RECT bigRect() { return { g_pos.x, g_pos.y, g_pos.x + g_size.cx, g_pos.y + g_size.cy }; }
static SIZE fitSize(int w, int h, bool sideOnly) {      // 글자를 읽을 수 있는 크기까지만 줄인다. 너무 작으면 세로를 늘리고, 옆만 끄는 중이면 가로를 늘린다
    float k = g_scale * Z_MIN; int pw = (int)ceil((P_W + 2 * MG) * k), ph = (int)ceil((P_H + 2 * MG) * k), ww = (int)ceil((W_W + 2 * MG) * k), wh = (int)ceil((W_H + 2 * MG) * k);
    w = max(w, pw); h = max(h, wh); if (w < ww && h < ph) { if (sideOnly) w = ww; else h = ph; } return { w, h };
}
static SIZE baseSize() { return { (LONG)((P_W + 2 * MG) * g_scale), (LONG)((P_H + 2 * MG) * g_scale) }; }
static void clampPos() {
    RECT r = workAt(bigRect()); if (g_max) { g_pos = { r.left, r.top }; g_size = { r.right - r.left, r.bottom - r.top }; layout(); return; }
    g_size = fitSize(min(g_size.cx, r.right - r.left), min(g_size.cy, r.bottom - r.top), false); layout();
    g_pos.x = max(r.left, min(g_pos.x, r.right - g_size.cx)); g_pos.y = max(r.top, min(g_pos.y, r.bottom - g_size.cy));
}
static void defaultPos() { RECT r; SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0); g_max = false; g_size = baseSize(); g_pos = { r.right - g_size.cx, r.top }; clampPos(); }
static void savePos() { setNum(L"max", g_max); if (g_max) return; setNum(L"x", g_pos.x); setNum(L"y", g_pos.y); setNum(L"w", (DWORD)(g_size.cx / g_scale + .5f)); setNum(L"h", (DWORD)(g_size.cy / g_scale + .5f)); setNum(L"placed", 1); setNum(L"layout", 2); }
static void loadPos() {
    if (!getNum(L"placed", 0)) { defaultPos(); return; }
    g_pos = { (LONG)getNum(L"x", 0), (LONG)getNum(L"y", 0) }; SIZE b = baseSize(); int w = (int)min((DWORD)20000, getNum(L"w", 0)), h = (int)min((DWORD)20000, getNum(L"h", 0)); if (w && h && getNum(L"layout", 0) < 2) {      // v17까지는 큰 창이 더 낮았다. 글자 크기가 그대로이도록 높이만 늘린다
        float a = min(w / 360.f, h / 570.f), b = min(w / 680.f, h / 360.f), z = min(Z_MAX, max(a, b)); h = max(h, (int)(z * ((b > a ? W_H : P_H) + 2 * MG) + .5f)); }
    g_size = w && h ? fitSize((int)(w * g_scale + .5f), (int)(h * g_scale + .5f), false) : b; layout(); clampPos();
    if (getNum(L"max", 0)) { g_max = true; clampPos(); }
}
static void toggleMax() {
    static RECT back; if (!g_max) { back = bigRect(); savePos(); g_max = true; clampPos(); }
    else { g_max = false; if (back.right > back.left) { g_pos = { back.left, back.top }; g_size = { back.right - back.left, back.bottom - back.top }; layout(); clampPos(); } else { setNum(L"max", 0); loadPos(); } }
    savePos(); paint();
}

// ---- 목표 달성 알림: 클릭이 통과하고 포커스를 가져가지 않는다 ----
const float TW = 460, TH = 200; const i64 T_LEN = 4200; static i64 g_toastT = -1; static int g_toastMin; static POINT g_toastPos;
static void drawToast(Graphics &g, float t) {            // t: 지난 시간(ms)
    float a = clamp01(t / 420), s = 1 + 2.2f * powf(a - 1, 3) + 1.2f * powf(a - 1, 2), y = 24 - 70 * (1 - s), w = 256, x = (TW - w) / 2, h = 84;
    static const Color CONF[] = { Color(255, 46, 124, 246), Color(255, 255, 188, 66), Color(255, 255, 112, 112), Color(255, 64, 200, 150), Color(255, 168, 203, 251) };
    float ct = (t - 260) / 1000;
    if (ct > 0 && ct < 2.2f) for (int i = 0; i < 36; i++) {
        float an = -PI_F * (.06f + .88f * ((i * 37) % 36) / 35.f), v = 150 + (i * 53) % 130, px = TW / 2 + cosf(an) * v * ct * 1.1f, py = 66 + sinf(an) * v * ct * .55f + 130 * ct * ct;
        GraphicsState gs = g.Save(); g.TranslateTransform(px, py); g.RotateTransform(i * 40 + ct * 400 * (i % 2 ? 1 : -1)); SolidBrush b(fade(CONF[i % 5], (2.2f - ct) * 1.2f)); g.FillRectangle(&b, -4.f, -2.5f, 8.f, 5.f); g.Restore(gs);
    }
    for (int i = 8; i > 0; i--) box(g, x - i * 1.5f, y - i * 1.5f + 4, w + i * 3.f, h + i * 3.f, 28 + i * 1.5f, Color(4, 20, 30, 50));
    box(g, x, y, w, h, 28, BG);
    float k = ease((t - 180) / 380), r = 24 * k, cx = x + 46, cy = y + h / 2; SolidBrush b(ACC); g.FillEllipse(&b, cx - r, cy - r, 2 * r, 2 * r);
    float c = ease((t - 420) / 380);
    if (c > 0) {
        Pen p(ONACC, 4); p.SetLineCap(LineCapRound, LineCapRound, DashCapRound); p.SetLineJoin(LineJoinRound);
        PointF A(cx - 10, cy + 1), B(cx - 3, cy + 8), C(cx + 10, cy - 7); float q = c * 2.6f; PointF P[3] = { A, B, C };
        if (q <= 1) { P[1] = PointF(A.X + (B.X - A.X) * q, A.Y + (B.Y - A.Y) * q); g.DrawLines(&p, P, 2); } else { q = (q - 1) / 1.6f; P[2] = PointF(B.X + (C.X - B.X) * q, B.Y + (C.Y - B.Y) * q); g.DrawLines(&p, P, 3); }
    }
    float o = ease((t - 240) / 360); text(g, L"목표 달성!", g_bold, 21, x + 86, y + 17 + 6 * (1 - o), fade(INK, o)); text(g, L"오늘 " + hm((i64)g_toastMin * 60000) + L" 그렸어요", g_med, 14, x + 86, y + 47 + 6 * (1 - o), fade(SUB, o));
}
static void startToast(int min) {
    g_toastMin = min; g_toastT = now(); HWND f = GetForegroundWindow(); MONITORINFO m; m.cbSize = sizeof m; GetMonitorInfoW(MonitorFromWindow(f ? f : g_wnd, MONITOR_DEFAULTTOPRIMARY), &m);
    g_toastPos = { (m.rcWork.left + m.rcWork.right - (LONG)(TW * g_scale)) / 2, m.rcWork.top + (LONG)(24 * g_scale) };   // 작은 시간 아래
}
static void stepToast() {
    if (g_toastT < 0) return;
    i64 t = now() - g_toastT; if (t >= T_LEN) { g_toastT = -1; ShowWindow(g_toast, SW_HIDE); return; }
    Canvas c(TW, TH); drawToast(*c.g, (float)t); c.show(g_toast, g_toastPos, (BYTE)(255 * clamp01((T_LEN - t) / 300.f)));
    SetWindowPos(g_toast, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

// ---- 작은 시간: 그림 프로그램이 앞에 있는 동안 항상 맨 위에 뜬다. 펜과 클릭은 그대로 통과하고 X만 눌린다 ----
static int g_miniPos;            // 0 위 가운데(기본), 5 표시하지 않음. 1~4는 v13까지 고를 수 있던 위 왼쪽, 위 오른쪽, 아래 왼쪽, 아래 오른쪽이며, 저장해 둔 사용자를 위해 자리만 지킨다
static bool g_miniOn, g_unlock, g_custom; static int g_btnHot, g_btnDown; const float MH = 34, XW = 26, BW = 2 * XW;     // g_unlock: 고정을 풀어 옮길 수 있는 상태, g_custom: 직접 옮긴 위치를 쓰는 중
static POINT g_miniAt;           // 직접 옮긴 위치(화면 좌표)
static W miniNote() { return g_unlock ? L"옮기는 중" : g_track.counting ? L"작업중..." : noTablet() ? L"태블릿 없음" : L"멈춤"; }
static float miniW(Graphics &g, i64 v) {               // 문구가 바뀌어도 폭은 그대로 둔다
    float n = 0; for (auto s : { L"작업중...", L"옮기는 중", noTablet() ? L"태블릿 없음" : L"" }) n = max(n, textW(g, s, g_med, 11));
    return 12 + (v >= 100 * 3600000LL ? 7 : 6) * textW(g, L"0", g_bold, 17) + 2 * 6 + 8 + n + 4 + BW;
}
static void drawMini(Graphics &g, i64 v, float w) {
    bool on = g_track.counting; box(g, 2, 2, w, MH - 6, 14, Color(28, 0, 0, 0)); if (g_unlock) box(g, 1, 1, w, MH - 6, 14, ACC); float e = g_unlock ? 2 : 0; box(g, 1 + e, 1 + e, w - 2 * e, MH - 6 - 2 * e, 14 - e, fade(BG, g_unlock ? 1 : on ? .94f : .85f));
    wchar_t s[24]; i64 t = v / 1000; swprintf(s, 24, L"%02d:%02d:%02d", (int)(t / 3600), (int)(t / 60 % 60), (int)(t % 60)); float x = 13, cw = textW(g, L"0", g_bold, 17);
    for (wchar_t *p = s; *p; p++) { float c = *p == L':' ? 6 : cw; text(g, W(1, *p), g_bold, 17, x + c / 2, *p == L':' ? 3.f : 4.f, RED, 1); x += c; }
    text(g, miniNote(), g_med, 11, x + 8, 8, g_unlock ? ACCTX : on ? RED : TX);
}
static void drawButtons(Graphics &g) {                 // 자물쇠와 X. 알파가 0인 곳은 클릭이 통과하므로 칸 전체를 아주 옅게 칠한다
    box(g, 0, 0, BW, MH - 6, 0, Color((BYTE)(1 + 255 / winAlpha()), 255, 255, 255)); if (g_btnHot) box(g, g_btnHot == 2 ? XW + 3 : 3, 4, 20, 20, 10, g_btnDown == g_btnHot ? ACC : HOV);      // 창을 투명하게 해도 0이 되지 않게 한다
    Color k = g_btnDown == 1 ? ONACC : g_unlock ? ACCTX : g_btnHot == 1 ? INK : SUB; Pen a(k, 1.6f); float s = g_unlock ? 4.f : 0;       // 풀리면 고리가 옆으로 열린다
    box(g, 8, 13, 10, 8, 2, k); g.DrawArc(&a, 10 + s, 7.f, 6.f, 7.f, 180.f, 180.f); g.DrawLine(&a, 10 + s, 10.f, 10 + s, 13.f); if (!g_unlock) g.DrawLine(&a, 16.f, 10.f, 16.f, 13.f);
    g.TranslateTransform(XW, 0); Pen p(g_btnDown == 2 ? ONACC : g_btnHot == 2 ? INK : SUB, 1.6f); g.DrawLine(&p, 9.5f, 10.5f, 16.5f, 17.5f); g.DrawLine(&p, 16.5f, 10.5f, 9.5f, 17.5f);
}
static POINT g_xPos;
static void paintX() { Canvas c(BW, MH - 6); drawButtons(*c.g); c.show(g_miniX, g_xPos, winAlpha()); }
static void clampMini(POINT &p, int w, int h) {        // 모니터를 빼거나 해상도를 바꿔도 화면 밖에 남지 않게 한다
    RECT r = { p.x, p.y, p.x + w, p.y + h }; MONITORINFO m; m.cbSize = sizeof m; GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &m);
    p.x = max(m.rcWork.left, min(p.x, m.rcWork.right - w)); p.y = max(m.rcWork.top, min(p.y, m.rcWork.bottom - h));
}
static void setUnlock(bool on) {                       // 고정하면 다시 클릭과 펜이 통과한다
    g_unlock = on; g_miniDrag = false; LONG_PTR s = GetWindowLongPtrW(g_mini, GWL_EXSTYLE); SetWindowLongPtrW(g_mini, GWL_EXSTYLE, on ? s & ~WS_EX_TRANSPARENT : s | WS_EX_TRANSPARENT);
}
static void keepAt(POINT p) { g_miniAt = p; g_custom = true; setNum(L"miniX", p.x); setNum(L"miniY", p.y); setNum(L"miniCustom", 1); }
static void pressButton(int x);
static LRESULT CALLBACK miniProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static POINT grab;                     // 고정을 푼 동안에만 메시지가 온다
    if (m == WM_LBUTTONDOWN || (m == WM_LBUTTONUP && !g_miniDrag)) {     // 창 순서를 맞추는 순간 버튼 창 위에 있었다면 버튼을 누른 것으로 본다
        RECT b; POINT p; GetWindowRect(g_miniX, &b); GetCursorPos(&p); if (PtInRect(&b, p)) { if (m == WM_LBUTTONUP) pressButton(p.x - b.left); return 0; }
    }
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_LBUTTONDOWN: if (g_unlock) { RECT r; GetWindowRect(h, &r); GetCursorPos(&grab); grab.x -= r.left; grab.y -= r.top; g_miniDrag = true; SetCapture(h); } return 0;
    case WM_MOUSEMOVE: case WM_LBUTTONUP: {
        SetCursor(LoadCursor(0, IDC_SIZEALL)); if (!g_miniDrag) return 0;
        RECT r; GetWindowRect(h, &r); POINT p; GetCursorPos(&p); p.x -= grab.x; p.y -= grab.y; g_miniAt = p; g_custom = true; g_xPos.x += p.x - r.left; g_xPos.y += p.y - r.top;
        const UINT f = SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE; SetWindowPos(h, 0, p.x, p.y, 0, 0, f); SetWindowPos(g_miniX, 0, g_xPos.x, g_xPos.y, 0, 0, f);
        if (m == WM_LBUTTONUP || !(w & MK_LBUTTON)) ReleaseCapture();          // 떼는 알림을 놓쳤어도 다음 움직임에서 끝낸다
        return 0; }
    case WM_CAPTURECHANGED: if (g_miniDrag) { g_miniDrag = false; RECT r; GetWindowRect(h, &r); POINT p = { r.left, r.top }; clampMini(p, r.right - r.left, r.bottom - r.top); keepAt(p); } return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void toggleUnlock() {                           // 풀 때는 지금 보이는 자리에서 시작한다
    if (!g_unlock && g_miniOn && !g_custom) { RECT r; GetWindowRect(g_mini, &r); keepAt({ r.left, r.top }); }
    setUnlock(!g_unlock);
}
static void pressButton(int x) {
    g_btnHot = g_btnDown = 0; if (x < XW * g_scale) toggleUnlock(); else setMini(5);
    tick(); if (g_set) InvalidateRect(g_set, 0, FALSE);
}
static LRESULT CALLBACK xProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_MOUSEMOVE: { int k = GET_X_LPARAM(l) < XW * g_scale ? 1 : 2; SetCursor(LoadCursor(0, IDC_HAND)); if (k != g_btnHot) { g_btnHot = k; paintX(); TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); } return 0; }
    case WM_MOUSELEAVE: g_btnHot = g_btnDown = 0; paintX(); return 0;
    case WM_LBUTTONDOWN: g_btnHot = g_btnDown = GET_X_LPARAM(l) < XW * g_scale ? 1 : 2; paintX(); return 0;
    case WM_LBUTTONUP: pressButton(GET_X_LPARAM(l)); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void stepMini() {
    static W sig; static i64 top, fresh; static HWND lastF; static RECT wa; bool want = (g_front || g_unlock) && g_miniPos < 5; i64 v = g_log.day(g_day), t = now();
    if (!want) { if (g_miniOn) { ShowWindow(g_mini, SW_HIDE); ShowWindow(g_miniX, SW_HIDE); } g_miniOn = false; sig.clear(); return; }
    HWND f = GetForegroundWindow(); if (f != lastF || t - top > 500) { if (f != lastF) fresh = t; lastF = f; MONITORINFO m; m.cbSize = sizeof m; if (GetMonitorInfoW(MonitorFromWindow(f ? f : g_wnd, MONITOR_DEFAULTTOPRIMARY), &m)) wa = m.rcWork; }
    if (g_miniDrag) return;                  // 끄는 동안에는 miniProc이 창을 옮긴다
    W s = std::to_wstring(v / 1000) + miniNote() + L"," + std::to_wstring(g_look) + L"," + (g_custom ? L"c" + std::to_wstring(g_miniAt.x) + L"," + std::to_wstring(g_miniAt.y) : L"p") + std::to_wstring(g_miniPos) + L"," + std::to_wstring(wa.left) + L"," + std::to_wstring(wa.top) + L"," + std::to_wstring(wa.right) + L"," + std::to_wstring(wa.bottom);
    if (s != sig) {
        static Bitmap tiny(1, 1, PixelFormat32bppPARGB); static Graphics mg(&tiny); sig = s; float w = miniW(mg, v); Canvas c(w + 4, MH); drawMini(*c.g, v, w);
        POINT p = { g_miniPos == 0 ? (wa.left + wa.right - c.w) / 2 : g_miniPos % 2 ? wa.left + 8 : wa.right - c.w - 8, g_miniPos < 3 ? wa.top + 4 : wa.bottom - c.h - 8 }; if (g_custom) { p = g_miniAt; clampMini(p, c.w, c.h); } c.show(g_mini, p, winAlpha());
        static int xs = -1; POINT x = { p.x + (LONG)((w + 1 - BW - 2) * g_scale), p.y + (LONG)g_scale }; int st = g_look * 8 + g_unlock * 4 + g_btnHot; if (st != xs || x.x != g_xPos.x || x.y != g_xPos.y) { xs = st; g_xPos = x; paintX(); }      // 버튼은 바뀔 때만
    }
    // 맨 위로 다시 올린다. 앞 프로그램이 바뀐 뒤 3초 동안은 0.5초, 그 뒤에는 1초마다. 창 순서를 물어 가려졌을 때만 올리면 실제 화면과 어긋나 계속 가려질 수 있다(v11의 버그)
    if (!g_miniOn || t - top > (t - fresh < 3000 ? 450 : 950)) { top = t; g_miniOn = true; const UINT fl = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW;
        SetWindowPos(g_mini, HWND_TOPMOST, 0, 0, 0, 0, fl); SetWindowPos(g_miniX, HWND_TOPMOST, 0, 0, 0, 0, fl); }
}

// ---- 창 순서: 큰 창은 보통 창처럼 누르거나 부를 때만 앞으로 오고, 다른 창을 누르면 그 뒤로 간다. 시간이 지났다고 앱이 순서를 바꾸지 않는다 ----
// 예외는 하나. [바탕화면 보기](Win+D)를 하면 바탕화면이 모든 창을 덮으므로 그동안만 위에 두고, 끝나면 원래 있던 자리로 되돌린다
static bool g_raised; static std::vector<HWND> g_above;      // g_above: 바탕화면이 덮기 전에 큰 창보다 앞에 있던 창들. 가까운 것부터
const UINT ZF = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
static bool deskCovers() {               // 바탕화면 창이 큰 창보다 앞에 있는지
    RECT a, b, c; GetWindowRect(g_wnd, &a); int k = 0; for (HWND h = GetWindow(g_wnd, GW_HWNDPREV); h && k < 4000; h = GetWindow(h, GW_HWNDPREV), k++) { wchar_t n[16] = L""; GetClassNameW(h, n, 16); if (isDesk(n) && IsWindowVisible(h) && GetWindowRect(h, &b) && IntersectRect(&c, &a, &b)) return true; }
    return false;
}
static void toTop() { SetWindowPos(g_wnd, HWND_TOPMOST, 0, 0, 0, 0, ZF); SetWindowPos(g_wnd, HWND_NOTOPMOST, 0, 0, 0, 0, ZF); g_raised = false; }      // 보통 창들 가운데 맨 앞
static void behind(HWND f) {             // 바탕화면 보기 전에 큰 창 앞에 있던 창 바로 뒤로 보낸다
    HWND at = f; for (HWND h : g_above) if (IsWindowVisible(h) && !IsIconic(h)) { at = h; break; }
    if (!(GetWindowLongW(at, GWL_EXSTYLE) & WS_EX_TOPMOST)) SetWindowPos(g_wnd, at, 0, 0, 0, 0, ZF);
}
static void order() {
    static HWND backF; static i64 backT;      // 바탕화면 보기가 끝날 때 Windows는 창을 하나씩 되살린다. 먼저 자리를 잡으면 늦게 살아난 창이 큰 창 앞에 놓이므로, 앞 창이 그대로면 잠시 뒤 한 번 더 맞춘다
    if (backF && now() - backT > 700) { HWND f = backF; backF = 0; if (!g_raised && !g_hidden && GetForegroundWindow() == f) behind(f); }
    if (g_hover) { POINT p; GetCursorPos(&p); if (WindowFromPoint(p) != g_wnd) { g_hover = false; g_hot = H_NONE; g_hotBar = -1; } }     // 벗어남 알림을 놓쳐도 가리킨 표시가 남지 않게
    if (!g_raised) {
        if (!g_desktop || g_hidden || !deskCovers()) return;
        g_above.clear(); int k = 0; for (HWND h = GetWindow(g_wnd, GW_HWNDPREV); h && k < 4000; h = GetWindow(h, GW_HWNDPREV), k++) { wchar_t n[16] = L""; GetClassNameW(h, n, 16); if (!isDesk(n) && IsWindowVisible(h) && !(GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_TOPMOST)) g_above.push_back(h); }
        g_raised = true; SetWindowPos(g_wnd, HWND_TOPMOST, 0, 0, 0, 0, ZF); return;
    }
    HWND f = GetForegroundWindow(); DWORD pid = 0; wchar_t c[32] = L""; if (!f) return; GetWindowThreadProcessId(f, &pid); GetClassNameW(f, c, 32);
    if (pid == GetCurrentProcessId() || isDesk(c) || !wcscmp(c, L"Shell_TrayWnd")) return;      // 아직 바탕화면을 보는 중
    toTop(); behind(f); backF = f; backT = now();
}

static void taskButton(bool on);
static void hideBig(bool toTray) {       // 최소화하면 작업 표시줄에, 닫으면 알림 영역에만 남는다. 둘 다 측정은 이어진다
    g_hidden = true; g_hover = false; g_hot = H_NONE; ShowWindow(g_wnd, SW_HIDE); if (toTray) taskButton(false);
}
static void closeBig() {                  // X 단추, Alt+F4, 작업 표시줄의 [창 닫기]
    if (closeQuits()) { DestroyWindow(g_wnd); return; }      // WM_DESTROY가 기록을 저장한다
    // closeTold: 1은 v18까지의 안내를 본 사람, 2는 끄는 방법을 고를 수 있다는 안내까지 본 사람
    if (getNum(L"closeTold", 0) < 2) { setNum(L"closeTold", 2); MessageBoxW(g_wnd, L"창만 닫히고, 프로그램은 백그라운드(창 없이 계속 실행되는 상태)에 남아 시간을 계속 잽니다.\n\n다시 열기: 화면 오른쪽 아래 알림 영역에서 빨간 스톱워치 아이콘을 누르세요.\n완전히 끝내기: 그 아이콘을 오른쪽 클릭하고 [종료]를 누르세요.\n\nX를 누를 때 프로그램이 완전히 꺼지게 하려면 설정에서 [X를 눌러도 백그라운드에서 계속 실행]을 끄세요.", L"Drawing_Time", MB_ICONINFORMATION | MB_TOPMOST); }
    hideBig(true);
}
static void raise() {
    if (g_hidden) { g_hidden = false; clampPos(); paint(); ShowWindow(g_wnd, SW_SHOWNOACTIVATE); taskButton(getNum(L"taskbar", 1)); }
    SetForegroundWindow(g_wnd); if (GetForegroundWindow() == g_wnd) { SetWindowPos(g_wnd, HWND_TOP, 0, 0, 0, 0, ZF); if (g_raised) toTop(); } else toTop();      // 앞 창이 되는 것을 Windows가 막으면 순서만이라도 맨 앞에 둔다
}

// ---- 작업 표시줄 버튼: 늘 최소화된 빈 창이 버튼만 맡는다. 큰 창은 바탕화면 위젯으로 남는다 ----
static LRESULT CALLBACK taskProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_QUERYOPEN: raise(); return FALSE;
    case WM_SYSCOMMAND: { UINT c = w & 0xFFF0; if (c == SC_RESTORE || c == SC_MAXIMIZE) { raise(); return 0; } if (c == SC_MOVE || c == SC_SIZE) return 0; break; }
    case WM_CLOSE: PostMessageW(g_wnd, WM_BIGCLOSE, 0, 0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void taskButton(bool on) {
    if (!on) { if (g_task) DestroyWindow(g_task); g_task = 0; return; }
    if (g_task) return;
    g_task = CreateWindowExW(WS_EX_APPWINDOW, L"DrawTimeTask", g_demo ? L"Drawing_Time_Demo" : L"Drawing_Time", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, 0, 0, 200, 100, 0, 0, g_inst, 0);
    if (g_task) ShowWindow(g_task, SW_SHOWMINNOACTIVE);
}

static bool openQuiet(const W &what) {
    SHELLEXECUTEINFOW e{}; e.cbSize = sizeof e; e.fMask = SEE_MASK_FLAG_NO_UI; e.lpVerb = L"open"; e.lpFile = what.c_str(); e.nShow = SW_SHOWNORMAL; return ShellExecuteExW(&e);
}
static void darkTitle(HWND h) {          // 제목 표시줄도 어둡게. 지원하지 않는 Windows에서는 아무 일도 없다
    static HMODULE m = LoadLibraryExW(L"dwmapi.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); typedef HRESULT(WINAPI * F)(HWND, DWORD, LPCVOID, DWORD); static F f = m ? (F)(void *)GetProcAddress(m, "DwmSetWindowAttribute") : 0; BOOL on = g_dark; if (f) f(h, 20, &on, sizeof on);      // 20 DWMWA_USE_IMMERSIVE_DARK_MODE
}
static void applyLook();
#include "settings.h"
#include "guide.h"
#include "update.h"

static void applyLook() {                // 테마나 투명도, Windows의 밝은 모드와 어두운 모드가 바뀌면 모든 창에 바로 입힌다
    g_dark = systemDark(); setColors(); paint(); paintX(); stepMini(); for (HWND h : { g_set, g_guide }) if (h) { darkTitle(h); InvalidateRect(h, 0, FALSE); }
}
// ---- 트레이와 메뉴 ----
static void tray(DWORD msg) {
    static W last; W tip = (g_demo ? L"Drawing_Time_Demo, 오늘 " : L"Drawing_Time, 오늘 ") + hm(g_log.day(g_day)); if (msg == NIM_MODIFY && tip == last) return; last = tip;
    NOTIFYICONDATAW n{}; n.cbSize = sizeof n; n.hWnd = g_wnd; n.uID = 1; n.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE; n.uCallbackMessage = WM_TRAY; n.hIcon = g_icon;
    lstrcpynW(n.szTip, tip.c_str(), 128); Shell_NotifyIconW(msg, &n);
}
static void relayout() { loadPos(); paint(); }       // 해상도가 잠깐 낮아졌다 돌아와도 저장해 둔 크기와 위치로 되돌린다
static void nextQuote() { g_skip++; g_quoteT = -10000; }
static void updateQuote() {               // 체험 모드는 10초를 10분으로 친다
    static int cur = -1, every, skip, q; static i64 t0 = now(); SYSTEMTIME s; GetLocalTime(&s); const int n = ARRAYSIZE(QUOTES);
    int slot = g_demo ? (int)((now() - t0) / (g_quoteMin * 60000 / DEMO_SPEED)) : (s.wHour * 60 + s.wMinute) / g_quoteMin, key = g_demo ? slot : g_day * (DAY_MIN / g_quoteMin) + slot;
    if (key != cur || skip != g_skip || every != g_quoteMin) {      // 순서를 섞는 계산은 바뀔 때만
        const bool first = cur < 0; q = quoteAt(g_day, slot + g_skip, n, g_quoteMin); if (!first && q == g_quote) q = quoteAt(g_day, slot + ++g_skip, n, g_quoteMin);      // 바뀔 때가 되면 반드시 다른 명언이 나오게 한다
        cur = key; skip = g_skip; every = g_quoteMin;
    }
    if (q != g_quote || g_quoteT < 0) { g_quote = q; g_quoteT = now(); }
}
static void resetPos() {                 // 큰 창은 처음 자리로, 작은 시간은 위 가운데로. 작은 시간을 꺼 두었으면 끈 채로 둔다
    defaultPos(); savePos(); paint(); g_custom = false; setNum(L"miniCustom", 0); if (g_miniPos < 5) setMini(0); setNum(L"miniLast", 0);
}
static void menu(HWND owner) {        // 알림 영역에서 열 때는 큰 창이 앞으로 나오지 않게 숨은 창이 주인이 된다
    POINT p; GetCursorPos(&p); HMENU m = CreatePopupMenu(); W other = g_other;
    if (g_update) { AppendMenuW(m, 0, M_UPDATE, (L"새 버전 " + updateName() + L" 받기").c_str()); AppendMenuW(m, MF_SEPARATOR, 0, 0); }
    AppendMenuW(m, 0, M_NEXT, L"다음 명언");
    AppendMenuW(m, MF_SEPARATOR, 0, 0);
    if (!other.empty()) AppendMenuW(m, 0, M_ADDAPP, (L"그림 프로그램으로 추가: " + other).c_str());
    AppendMenuW(m, 0, M_RESETPOS, L"위치 처음으로");
    AppendMenuW(m, 0, M_SETTINGS, L"설정");
    AppendMenuW(m, MF_SEPARATOR, 0, 0); AppendMenuW(m, 0, M_QUIT, L"종료");
    SetForegroundWindow(owner); int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, p.x, p.y, 0, owner, 0); DestroyMenu(m); g_hover = false; g_hot = H_NONE; g_hotBar = -1;    // 메뉴가 떠 있는 동안에는 벗어남 알림이 오지 않는다
    switch (c) {
    case M_NEXT: nextQuote(); break;
    case M_UPDATE: openUpdate(); break;
    case M_ADDAPP: { g_other = other; addApp(); if (g_set) InvalidateRect(g_set, 0, FALSE); break; }
    case M_SETTINGS: openSettings(); break;
    case M_RESETPOS: resetPos(); break;
    case M_QUIT: DestroyWindow(g_wnd); break;
    }
}

// ---- 주기 처리 ----
static bool g_resizing;                  // 큰 창의 크기를 끌어서 바꾸는 중
static void tick() {
    static i64 lastSlow = -1000, lastTray; static UINT rate; static W sig; i64 t = now();
    if (t - lastSlow >= 150) { lastSlow = t; checkFront(); order(); }
    static i64 lost; if (!g_mouseDown || g_front || g_guide) lost = t; else if (t - lost > 1000) g_mouseDown = false;      // 누른 채 화면이 잠기면 떼는 신호가 오지 않는다. 돌아와서 움직이기만 해도 세는 것을 막는다. 안내의 연습은 그림 프로그램 밖에서 긋는 것이라 뺀다
    int d = today(); if (d != g_day) { save(); backup(); g_day = d; g_goal = g_log.day(d) / GOAL_MS; g_chart = t; }
    addTime(g_track.advance(t, g_front));
    i64 v = g_log.day(g_day); if (v / GOAL_MS > g_goal) { g_goal = v / GOAL_MS; startToast((int)g_goal * 20); }
    if (t - g_lastSave > 10000) save();
    if (t - lastTray > 30000) { lastTray = t; tray(NIM_MODIFY); }
    W h = hero(v); if (h != g_heroCur) { g_heroPrev = g_heroCur; g_heroCur = h; g_roll = t; }
    updateQuote(); static W clock; i64 rest = updateClock(); const bool sec = clock != g_clock; clock = g_clock;
    bool whole = t - g_intro < 950 || t - g_pressT < FLASH_MS + 40 || t - g_chart < 1000 || t - g_quoteT < 550, anim = whole || t - g_roll < 350;
    W s = std::to_wstring(v / 1000) + (g_track.counting ? L"a" : L"b") + (noTablet() ? L"n" : L"t") + (t - g_penSeen < 2000 && !g_front ? L"o" : L"i") + (saveBad() ? L"x" : L"") + std::to_wstring(g_hot) + L"," + std::to_wstring(g_hotBar) + (g_hover ? L"h" : L"");
    guideTick(); stepMini(); static i64 painted; if (g_resizing) { static SIZE ls; static POINT lp; if (ls.cx != g_size.cx || ls.cy != g_size.cy || lp.x != g_pos.x || lp.y != g_pos.y) { ls = g_size; lp = g_pos; paint(); } } else if (anim || (s != sig && (!g_track.counting || t - painted >= 100))) { sig = s; painted = t; paint(whole); if (sec && !whole) paint(false, true); } else if (sec) paint(false, true);      // 현재 시각은 초가 바뀔 때 그 숫자만 고친다
    if (!whole && !g_hover && !g_resizing && g_card) dropCard();       // 부분만 고칠 때는 바탕색이면 되므로 메모리를 돌려준다
    stepToast();
    UINT want = anim || g_resizing || g_toastT >= 0 ? 15 : (g_demo && g_track.counting) || (g_guide && !g_prac.down.empty()) ? 40 : g_track.counting || g_hover || g_guide || g_unlock ? 100 : 200; if (want == 200 && !g_hidden && rest < 200) want = (UINT)rest + 2;      // 초가 바뀌는 때에 맞춰 깨어난다
    if (want != rate) { rate = want; SetTimer(g_wnd, 1, want, 0); }
}
static void hoverAt(int x, int y) {
    g_hot = hitTest(x / g_scale / L.z, y / g_scale / L.z, g_hotBar);
}
static int edgeAt(int px, int py) {       // 1 왼쪽, 2 오른쪽, 4 위, 8 아래. 카드 가장자리 안팎을 잡는다
    if (g_max) return 0;
    float x = px / g_scale / L.z - L.mg, y = py / g_scale / L.z - L.mg, t = 8 / L.z, c = 24 / L.z; if (x < -t || y < -t || x > L.w + t || y > L.h + t) return 0;
    int e = (x < t ? 1 : x > L.w - t ? 2 : 0) | (y < t ? 4 : y > L.h - t ? 8 : 0); if (e & 3) e |= y < c ? 4 : y > L.h - c ? 8 : 0; if (e & 12) e |= x < c ? 1 : x > L.w - c ? 2 : 0; return e;
}
static const wchar_t *edgeCursor(int e) { return e == 5 || e == 10 ? IDC_SIZENWSE : e == 6 || e == 9 ? IDC_SIZENESW : e & 3 ? IDC_SIZEWE : IDC_SIZENS; }
static void resizeTo(int e, const RECT &from, int dx, int dy) {      // 끄는 쪽의 반대편은 제자리에 둔다
    int w = from.right - from.left + (e & 1 ? -dx : e & 2 ? dx : 0), h = from.bottom - from.top + (e & 4 ? -dy : e & 8 ? dy : 0); RECT a = workAt(from);
    SIZE s = fitSize(min(w, (int)(a.right - a.left)), min(h, (int)(a.bottom - a.top)), !(e & 12)); g_size = s; g_pos = { e & 1 ? from.right - s.cx : from.left, e & 4 ? from.bottom - s.cy : from.top }; layout();
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static POINT down, from; static RECT was; static bool press, drag; static int edge;
    if (m == g_taskbarMsg && m) { tray(NIM_ADD); return 0; }
    switch (m) {
    case WM_INPUT: onInput((HRAWINPUT)l); break;
    case WM_INPUT_DEVICE_CHANGE: g_devs.erase(std::remove_if(g_devs.begin(), g_devs.end(), [&](Dev &d) { return d.h == (HANDLE)l; }), g_devs.end()); scanDevices(); return 0;
    case WM_TIMER: tick(); return 0;
    case WM_SYSCOMMAND: if ((w & 0xFFF0) == SC_CLOSE) { closeBig(); return 0; } break;      // Alt+F4도 X 단추와 같다
    case WM_LBUTTONDOWN: press = true; drag = false; GetCursorPos(&down); from = g_pos; was = bigRect(); edge = edgeAt(GET_X_LPARAM(l), GET_Y_LPARAM(l)); SetCapture(h); hoverAt(GET_X_LPARAM(l), GET_Y_LPARAM(l)); if (!edge && g_hot != H_BAR && g_hot != H_NONE) { g_press = g_hot; g_pressT = now(); tick(); } return 0;
    case WM_MOUSEMOVE: {
        if (press && !(w & MK_LBUTTON)) ReleaseCapture();       // 떼는 알림을 놓친 경우
        if (press) {
            POINT p; GetCursorPos(&p); if (!drag && abs(p.x - down.x) + abs(p.y - down.y) > (edge ? 2 : 6)) drag = !g_max;
            if (drag && edge) { SetCursor(LoadCursor(0, edgeCursor(edge))); resizeTo(edge, was, p.x - down.x, p.y - down.y); g_resizing = true; return 0; }      // 그리기는 WM_TIMER가 맡아 신호가 밀리지 않게 한다
            if (drag) { g_pos = { from.x + p.x - down.x, from.y + p.y - down.y }; SetWindowPos(h, 0, g_pos.x, g_pos.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
        }
        bool in = g_hover; g_hover = true; hoverAt(GET_X_LPARAM(l), GET_Y_LPARAM(l)); if (!in) tick(); int e = press ? 0 : edgeAt(GET_X_LPARAM(l), GET_Y_LPARAM(l)); if (e) g_hot = H_NONE; SetCursor(LoadCursor(0, e ? edgeCursor(e) : g_hot != H_NONE && g_hot != H_BAR ? IDC_HAND : IDC_ARROW));
        TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); return 0; }
    case WM_MOUSELEAVE: g_hover = false; g_hot = H_NONE; g_hotBar = -1; return 0;
    case WM_CAPTURECHANGED: if (press && drag) { clampPos(); savePos(); paint(); } press = drag = g_resizing = false; return 0;
    case WM_LBUTTONUP: {
        if (!press) return 0;
        bool dr = drag; ReleaseCapture(); if (dr) return 0;
        hoverAt(GET_X_LPARAM(l), GET_Y_LPARAM(l));
        if (g_hot == H_WEEK || g_hot == H_MONTH) { g_month = g_hot == H_MONTH; setNum(L"month", g_month); g_chart = now(); }
        else if (g_hot == H_QUOTE) nextQuote();
        else if (g_hot == H_GEAR) openSettings();
        else if (g_hot == H_MIN) hideBig(false);
        else if (g_hot == H_MAX) toggleMax();
        else if (g_hot == H_CLOSE) closeBig();
        else if (g_hot == H_UPDATE) openUpdate();
        return 0; }
    case WM_RBUTTONUP: menu(h); return 0;
    case WM_BIGCLOSE: closeBig(); return 0;
    case WM_TRAY: if (l == WM_LBUTTONUP) raise(); else if (l == WM_RBUTTONUP) menu(g_toast); else if (l == NIN_BALLOONUSERCLICK) openUpdate(); return 0;
    case WM_UPDATE: onUpdate((int)w); return 0;
    case WM_DISPLAYCHANGE: relayout(); return 0;
    case WM_SETTINGCHANGE: if (w == SPI_SETWORKAREA && !press) relayout(); else if (systemDark() != g_dark) applyLook(); return 0;      // 작업 표시줄을 옮기거나 키운 경우, 밝은 모드와 어두운 모드를 바꾼 경우
    case WM_QUERYENDSESSION: save(); return TRUE;
    case WM_ENDSESSION: if (w) save(); return 0;
    case WM_DESTROY: save(); taskButton(false); tray(NIM_DELETE); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void openPaint() {                 // 이름만 넘기면 실행 파일 옆의 가짜 mspaint.exe가 먼저 열릴 수 있어 전체 경로로 연다
    wchar_t sys[MAX_PATH] = L"", loc[MAX_PATH] = L""; GetSystemDirectoryW(sys, MAX_PATH); SHGetFolderPathW(0, CSIDL_LOCAL_APPDATA, 0, 0, loc);
    // 차례로 Windows 11의 스토어판 그림판, Windows 10의 그림판, 그림판 전용 주소
    if (!openQuiet(W(loc) + L"\\Microsoft\\WindowsApps\\mspaint.exe") && !openQuiet(W(sys) + L"\\mspaint.exe")) openQuiet(L"ms-paint:");
}
static void demoData() {
    static const int MIN[] = { 95, 0, 140, 60, 175, 30, 110, 0, 85, 150, 45, 120, 0, 70 }; int ms = monthStart(g_day);
    for (int d = min(ms, weekStart(g_day)); d < g_day; d++) g_log.ms[d] = MIN[(d % 14 + 14) % 14] * 60000LL;
    g_log.ms[g_day] = (17 * 60 + 40) * 1000;
}
#ifdef SHOT
static void drawAll(Graphics &g) { drawCard(g); drawWidget(g); }
static void shot(const wchar_t *name, float w, float h, void (*f)(Graphics &)) {
    Canvas c(w, h); f(*c.g); Bitmap o((INT)c.w, (INT)c.h, PixelFormat32bppARGB); { Graphics g(&o); g.Clear(Color(255, 120, 150, 175)); g.DrawImage(c.img, 0, 0, c.w, c.h); }
    CLSID png = { 0x557cf406, 0x1a04, 0x11d3, { 0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e } }; o.Save(name, &png, 0);
}
static void shots() {
    i64 t = now(); g_track.idle = IDLE_DEF * 1000; g_intro = g_chart = t - 5000; g_quoteT = t - 5000; g_scale = 1; g_heroCur = g_heroPrev = L""; g_tablet = true; g_size = baseSize(); layout();
    FILE *f = _wfopen(L"fit.txt", L"w"); Canvas c(winW(), winH()); int bad = 0;
    for (auto &q : QUOTES) { size_t n = wrap(*c.g, q.text, g_med, 14, P_W - 2 * PAD - 32).size(); float w = 0; for (auto &l : wrap(*c.g, q.text, g_med, 14, P_W - 2 * PAD - 32)) w = max(w, textW(*c.g, l, g_med, 14)); float a = textW(*c.g, q.who, g_med, 11);
        if (n > 3 || w > P_W - 2 * PAD - 32 || a > P_W - 2 * PAD - 32) { bad++; fprintf(f, "%d: lines %d w %.0f who %.0f\n", (int)(&q - QUOTES), (int)n, w, a); } }
    fprintf(f, "bad %d of %d\n", bad, (int)ARRAYSIZE(QUOTES)); fclose(f);
    g_scale = 3; g_track.counting = true; shot(L"m1.png", 240, MH, [](Graphics &g) { drawMini(g, 872000, miniW(g, 872000)); }); g_track.counting = false; shot(L"m2.png", 240, MH, [](Graphics &g) { drawMini(g, 45296000, miniW(g, 45296000)); });
    g_demo = g_tablet = false; shot(L"m3.png", 240, MH, [](Graphics &g) { drawMini(g, 0, miniW(g, 0)); }); for (bool u : { false, true }) { g_unlock = u; shot(u ? L"m6.png" : L"m5.png", 240, MH, [](Graphics &g) { float w = miniW(g, 4354000); drawMini(g, 4354000, w); g.TranslateTransform(w + 1 - BW - 2, 1); drawButtons(g); }); } g_unlock = false; g_scale = 2; shot(L"m4.png", winW(), winH(), drawAll); g_scale = 1; g_demo = g_tablet = true;
    g_scale = 1.5f; g_demo = false; g_setTab = 0; for (int k = 0; k < 3; k++) { wchar_t n[16]; swprintf(n, 16, L"t%d.png", k); g_setHot = S_INFO + k; g_input = k; g_setY = k ? 200.f : 0; shot(n, SW, SH, [](Graphics &g) { drawSettings(g, SH); }); } g_setHot = 0; g_input = IN_PEN; for (g_setTab = 0; g_setTab < 3; g_setTab++) { wchar_t n[16]; swprintf(n, 16, L"s%d.png", g_setTab); g_setY = 0; shot(n, SW, g_setTab ? 1300 : 960, [](Graphics &g) { drawSettings(g, g_setTab ? 1300 : 960); }); } g_scale = 1; g_demo = true;
    g_scale = g_gScale = 1; for (int v = 0; v < 14; v++) {
        static const int ST[] = { -1, ST_HELLO, ST_TABLET, ST_TABLET, ST_PEN, ST_PEN, ST_APP, ST_APP, ST_STREAM, ST_DONE, ST_PEN, ST_INPUT, ST_PEN, ST_TABLET }; g_input = v == 12 ? IN_MOUSE : v == 13 ? IN_BOTH : IN_PEN; g_demo = false; g_gStep = ST[v]; g_tablet = v != 2 && v != 13; g_gHelp = v == 10; g_other = v == 6 ? L"mypaint.exe" : L""; g_appSeen = v == 7; g_appBase = g_log.day(g_day) - (v == 7 ? 4200 : 0); g_front = v == 7;
        g_pracMs = v == 5 ? 3400 : 0; g_liftOk = v == 5; g_inkMs = v == 4 ? 3000 : 0; g_ink.clear(); if (v == 5) { g_ink.push_back({}); for (int i = 0; i < 90; i++) g_ink[0].push_back(PointF(90 + i * 3.3f, 320 + 45 * sinf(i * .25f))); }
        wchar_t n[16]; swprintf(n, 16, L"g%02d.png", v); shot(n, GW, GH, drawGuide); } g_input = IN_PEN; g_demo = g_tablet = true; g_front = false; g_other = L"";
    for (int v = 0; v < 3; v++) { SIZE z[] = { { 760, 420 }, { 1600, 860 }, { 560, 700 } }; g_max = v == 1; g_size = z[v]; layout(); g_scale = L.z; g_log.ms[g_day] = 134 * 60000 + 27000; wchar_t n[16]; swprintf(n, 16, L"w%d.png", v); shot(n, winW(), winH(), drawAll); g_scale = 1; } g_max = false; g_size = baseSize(); layout();
    g_demo = false; g_scale = 2; for (int v = 0; v < THEME_N * 2; v++) {      // 테마 전부. a는 한 주, b는 한 달, c는 설정
        g_theme = v / 2; g_dark = v % 2; setColors(); g_track.counting = true; g_log.ms[g_day] = 134 * 60000 + 27000; wchar_t n[24]; for (int w = 0; w < 2; w++) { g_month = w; swprintf(n, 24, L"theme%d%lc%lc.png", g_theme, g_dark ? L'd' : L'l', L"ab"[w]); shot(n, winW(), winH(), drawAll); } g_month = false;
        g_setTab = 0; g_setY = 0; g_clear = 20; swprintf(n, 24, L"theme%d%lcc.png", g_theme, g_dark ? L'd' : L'l'); shot(n, SW, 1420, [](Graphics &g) { drawSettings(g, 1420); }); g_clear = 0; } g_theme = 0; g_dark = false; setColors(); g_track.counting = false; g_demo = true; g_scale = 1;
    { const int day = g_day; const auto ms = g_log.ms; g_scale = 2; for (int v = 0; v < 6; v++) {      // 초 표시, 오지 않은 날(주, 달의 처음과 끝), X의 안내
        g_day = v < 2 ? dayOf(2027, 1, 2) : v == 2 ? dayOf(2027, 1, 30) : v == 3 ? dayOf(2027, 1, 29) : dayOf(2027, 1, 13); g_month = v > 0 && v < 5; g_log.ms.clear(); for (int d = g_day - 30; d < g_day; d++) g_log.ms[d] = d % 3 ? (d % 5) * 20 * 60000LL : 17000; if (v < 2) { g_log.ms.clear(); g_log.ms[g_day - 4] = 12000; } g_log.ms[g_day] = v < 2 ? 45000 : 3000000;
        g_hot = v == 0 || v == 5 ? H_CLOSE : H_NONE; g_hotBar = v == 4 ? 20 : -1; wchar_t n[16]; swprintf(n, 16, L"f%d.png", v); shot(n, winW(), winH(), drawAll); } g_hot = H_NONE; g_hotBar = -1; g_month = false; g_day = day; g_log.ms = ms; g_scale = 1; }
    int k = 0; for (int i : { 0, 14, 34, 74, 90, (int)ARRAYSIZE(QUOTES) - 2 }) { g_quote = i; wchar_t n[16]; swprintf(n, 16, L"q%d.png", k++); g_log.ms[g_day] = 134 * 60000 + 27000; shot(n, winW(), winH(), drawAll); }
}
#endif
// 하나만 실행한다. 다른 위치나 이전 이름의 파일이 떠 있으면 저장하고 끝내게 한 뒤 이어받는다
static bool single() {
    for (int i = 0; i < 50; i++) {
        HANDLE m = CreateMutexW(0, FALSE, g_demo ? L"DrawTimeDemoOnce" : L"DrawTimeOnce");
        if (GetLastError() != ERROR_ALREADY_EXISTS) return true;
        if (m) CloseHandle(m);
        HWND o = FindWindowW(g_demo ? L"DrawTimeDemo" : L"DrawTime", 0); DWORD pid = 0;
        if (o && GetWindowThreadProcessId(o, &pid)) {
            wchar_t p[MAX_PATH] = L""; DWORD n = MAX_PATH; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            bool same = !h || !QueryFullProcessImageNameW(h, 0, p, &n) || !_wcsicmp(p, exePath().c_str()); if (h) CloseHandle(h);
            if (same) { AllowSetForegroundWindow(pid); PostMessageW(o, WM_TRAY, 0, WM_LBUTTONUP); return false; }
            PostMessageW(o, WM_CLOSE, 0, 0);
        }
        Sleep(100);
    }
    return false;
}
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR cmd, int) {
    // Windows의 DLL이 나중에 부르는 DLL(인터넷 연결 때의 ncrypt.dll 등)도 시스템 폴더에서만 찾게 한다. 없으면 실행 파일 옆의 가짜가 먼저 실행된다
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    g_inst = hi; W me = exePath(); me = lower(me.substr(me.find_last_of(L'\\') + 1)); g_demo = me.find(L"demo") != W::npos || wcsstr(cmd, L"--demo");
    if (!single()) return 0;
    HDC dc = GetDC(0); g_scale = GetDeviceCaps(dc, LOGPIXELSX) / 96.f; ReleaseDC(0, dc);
    ULONG_PTR tok; GdiplusStartupInput gi; GdiplusStartup(&tok, &gi, 0); loadFonts();
    wchar_t p[MAX_PATH]; SHGetFolderPathW(0, CSIDL_LOCAL_APPDATA, 0, 0, p); g_dir = W(p) + (g_demo ? L"\\DrawTimeDemo" : L"\\DrawTime"); CreateDirectoryW(g_dir.c_str(), 0);
    g_day = today(); if (g_demo) demoData(); else load();
    if (g_loadFailed) MessageBoxW(0, L"저장된 작업 시간을 읽지 못했습니다. 기록을 지키기 위해 이번에는 저장하지 않습니다. PC를 다시 켠 뒤 열어 주세요.", L"Drawing_Time", MB_ICONWARNING);
#ifdef SHOT
    setColors(); updateClock(); if (wcsstr(cmd, L"--shot")) { shots(); return 0; }
#endif
    g_goal = g_log.day(g_day) / GOAL_MS; g_heroCur = g_heroPrev = hero(g_log.day(g_day)); g_month = getNum(L"month", 0); g_input = min((int)IN_BOTH, max(0, (int)getNum(L"input", IN_PEN)));
    g_track.idle = idleSec(getNum(L"idle", IDLE_DEF)) * 1000LL;
    g_quoteMin = quoteMin(getNum(L"quoteMin", QUOTE_DEF)); g_custom = getNum(L"miniCustom", 0); g_miniAt = { (LONG)getNum(L"miniX", 0), (LONG)getNum(L"miniY", 0) };
    g_theme = pickTheme(getNum(L"theme", THEME_SYSTEM)); g_clear = (int)min((DWORD)CLEAR_MAX, getNum(L"clear", 0)); g_dark = systemDark(); setColors();
    g_icon = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    WNDCLASSW c{}; c.lpfnWndProc = proc; c.hInstance = hi; c.hIcon = g_icon; c.lpszClassName = g_demo ? L"DrawTimeDemo" : L"DrawTime"; RegisterClassW(&c);
    WNDCLASSW tc{}; tc.lpfnWndProc = DefWindowProcW; tc.hInstance = hi; tc.lpszClassName = L"DrawTimeToast"; RegisterClassW(&tc);
    tc.lpfnWndProc = xProc; tc.lpszClassName = L"DrawTimeX"; tc.hCursor = LoadCursor(0, IDC_HAND); RegisterClassW(&tc);
    tc.lpfnWndProc = taskProc; tc.lpszClassName = L"DrawTimeTask"; tc.hCursor = 0; tc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)); RegisterClassW(&tc);
    tc.lpfnWndProc = miniProc; tc.lpszClassName = L"DrawTimeMini"; tc.hIcon = 0; RegisterClassW(&tc);
    g_taskbarMsg = RegisterWindowMessageW(L"TaskbarCreated");
    loadPos();
    const DWORD ex = WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    g_wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW, c.lpszClassName, g_demo ? L"Drawing_Time_Demo" : L"Drawing_Time", WS_POPUP, g_pos.x, g_pos.y, 10, 10, 0, 0, hi, 0);
    g_toast = CreateWindowExW(ex | WS_EX_TRANSPARENT | WS_EX_TOPMOST, L"DrawTimeToast", L"", WS_POPUP, 0, 0, 10, 10, 0, 0, hi, 0);
    g_mini = CreateWindowExW(ex | WS_EX_TRANSPARENT | WS_EX_TOPMOST, L"DrawTimeMini", L"", WS_POPUP, 0, 0, 10, 10, 0, 0, hi, 0); g_miniPos = min(5, (int)getNum(L"mini", 0));
    g_miniX = CreateWindowExW(ex | WS_EX_TOPMOST, L"DrawTimeX", L"", WS_POPUP, 0, 0, 10, 10, 0, 0, hi, 0);
    tc.lpfnWndProc = setProc; tc.lpszClassName = L"DrawTimeSettings"; tc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)); RegisterClassW(&tc);
    tc.lpfnWndProc = guideProc; tc.lpszClassName = L"DrawTimeGuide"; RegisterClassW(&tc);
    if (!g_wnd || !g_toast || !g_mini || !g_miniX) return 1;
    loadHid(); scanDevices(); g_lastSave = g_intro = g_chart = now();
    const bool guide = !getNum(L"guideDone", 0); if (!g_demo) fixAutorun(); else if (!guide) openPaint();      // 안내가 있으면 그림판은 그 단계에서 연다
    const bool shown = !applyCapture(); if (shown) setNum(L"hideCapture", 0);      // 숨기지 못했는데 켜진 것으로 보이면 안 된다
    updateQuote(); updateClock(); paint(); ShowWindow(g_wnd, SW_SHOW); SetForegroundWindow(g_wnd); tray(NIM_ADD); taskButton(getNum(L"taskbar", 1)); SetTimer(g_wnd, 1, 15, 0);
    if (!g_demo) checkUpdate();
    if (shown) MessageBoxW(g_wnd, NO_HIDE, L"Drawing_Time", MB_ICONINFORMATION | MB_TOPMOST);
    if (guide) openGuide(fromZip() ? ST_UNZIP : ST_HELLO);
    MSG msg; while (GetMessageW(&msg, 0, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
