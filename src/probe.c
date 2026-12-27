// E2E Test 도우미: 떠 있는 창의 이름, 상태, 위치를 파일로 적는다.
#include <windows.h>
#include <stdio.h>
static FILE *f; static int n;
static BOOL CALLBACK each(HWND h, LPARAM l) {
    char c[64]; RECT r; (void)l; if (!IsWindowVisible(h)) return 1;
    GetClassNameA(h, c, 64); GetWindowRect(h, &r); fprintf(f, "%d %s%s%s %ld %ld %ld %ld\n", n++, c, GetWindowLongA(h, GWL_EXSTYLE) & WS_EX_TOPMOST ? " top" : "", IsIconic(h) ? " min" : "", r.left, r.top, r.right, r.bottom); return 1;
}
int main(void) { f = fopen("C:\\probe.tmp", "w"); EnumWindows(each, 0); { RECT m = { 0 }, x = { 0 }; GetWindowRect(FindWindowA("DrawTimeMini", 0), &m); GetWindowRect(FindWindowA("DrawTimeX", 0), &x); POINT a = { m.left + 50, m.top + 14 }, b = { x.right - 12, x.top + 14 }; char c[64] = "", d[64] = ""; GetClassNameA(WindowFromPoint(a), c, 64); GetClassNameA(WindowFromPoint(b), d, 64); fprintf(f, "point %s %s\n", c, d); } fclose(f); MoveFileExA("C:\\probe.tmp", "C:\\probe.txt", MOVEFILE_REPLACE_EXISTING); return 0; }
