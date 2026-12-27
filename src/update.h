// 업데이트 확인: 켠 뒤 한 번 GitHub에 최신 버전 번호만 묻는다. 새 버전이 있을 때만 알리고, 누르면 다운로드 페이지를 연다.
// 내려받거나 설치하지 않는다. 실패하면 아무것도 띄우지 않는다. 공식 문서: https://docs.github.com/en/rest/releases/releases
#pragma once
#include <winhttp.h>
#include "about.h"
#define UPDATE_REPO L"rifling2617/Drawing_Time"      // 릴리스를 올리는 저장소. 옮길 때는 여기만 고친다. 릴리스 태그는 APP_VERSION과 같은 v13 형식
#ifndef UPDATE_HOST                      // 시험 빌드에서만 바꾼다(update_e2e.sh)
#define UPDATE_HOST L"api.github.com"
#define UPDATE_PORT INTERNET_DEFAULT_HTTPS_PORT
#define UPDATE_FLAGS WINHTTP_FLAG_SECURE
#endif
#define WM_UPDATE (WM_APP + 3)

static int askLatest(bool &reached) {    // 최신 버전 번호. 알 수 없으면 0. reached: 서버의 답을 받았는지
    // winhttp.dll도 hid.dll처럼 시스템 폴더에서만, 확인할 때만 불러온다
    reached = false; HMODULE m = LoadLibraryExW(L"winhttp.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!m) return 0;
#define F(n) auto n = (decltype(&WinHttp##n))(void *)GetProcAddress(m, "WinHttp" #n)
    F(Open); F(SetTimeouts); F(Connect); F(OpenRequest); F(SendRequest); F(ReceiveResponse); F(QueryHeaders); F(ReadData); F(CloseHandle);
#undef F
    if (!Open || !SetTimeouts || !Connect || !OpenRequest || !SendRequest || !ReceiveResponse || !QueryHeaders || !ReadData || !CloseHandle) return 0;
    int found = 0; HINTERNET s = Open(L"Drawing_Time", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, 0, 0, 0), c = 0, r = 0;
    if (s) { SetTimeouts(s, 10000, 10000, 10000, 10000); c = Connect(s, UPDATE_HOST, UPDATE_PORT, 0); }
    if (c) r = OpenRequest(c, L"GET", L"/repos/" UPDATE_REPO L"/releases/latest", 0, 0, 0, UPDATE_FLAGS);
    if (r && SendRequest(r, L"Accept: application/vnd.github+json\r\n", (DWORD)-1, 0, 0, 0, 0) && ReceiveResponse(r, 0)) {
        reached = true; DWORD code = 0, n = sizeof code; std::string b; char buf[4096];
        if (QueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &code, &n, 0) && code == 200)
            while (b.size() < 1 << 20 && ReadData(r, buf, sizeof buf, &n) && n) b.append(buf, n);
        found = latestVersion(b);
    }
    for (HINTERNET h : { r, c, s }) if (h) CloseHandle(h);
    return found;
}
static DWORD WINAPI updateThread(void *) {      // PC를 막 켜서 아직 인터넷이 안 붙었으면 1분 뒤와 10분 뒤에 다시 본다
    for (DWORD wait : { 1000, 60000, 600000 }) {
        Sleep(wait); bool reached; int v = askLatest(reached);
        if (v > _wtoi(APP_VERSION + 1)) PostMessageW(g_wnd, WM_UPDATE, v, 0);
        if (reached) break;
    }
    return 0;
}
static void checkUpdate() { HANDLE t = CreateThread(0, 0, updateThread, 0, 0, 0); if (t) CloseHandle(t); }
static void openUpdate() { openQuiet(L"https://github.com/" UPDATE_REPO L"/releases/latest"); }      // 받은 답 속의 주소는 쓰지 않는다
static void onUpdate(int v) {            // 큰 창과 메뉴에는 계속, Windows 알림은 새 버전마다 한 번만
    g_update = v; paint(); if (getNum(L"updateTold", 0) >= (DWORD)v) return;
    setNum(L"updateTold", v); NOTIFYICONDATAW n{}; n.cbSize = sizeof n; n.hWnd = g_wnd; n.uID = 1; n.uFlags = NIF_INFO; n.dwInfoFlags = NIIF_INFO | NIIF_RESPECT_QUIET_TIME;
    lstrcpynW(n.szInfoTitle, (L"새 버전 " + updateName() + L"이 나왔어요").c_str(), 64); lstrcpynW(n.szInfo, L"여기를 누르면 다운로드 페이지가 열립니다.", 256); Shell_NotifyIconW(NIM_MODIFY, &n);
}
