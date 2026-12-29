// Security Test: 깨진 기록 파일과 펜 신호를 무작위로 넣는다. AddressSanitizer와 UBSan을 켜고 빌드한다.
#include "core.h"
#include <cstdlib>
int main() {
    srand(7); long n = 0; const char *seed = "2026-12-24 1234\n2026-02-30 90000\r\n-1-1-1 1\n";
    for (int i = 0; i < 200000; i++) {
        std::string s = seed; for (int k = rand() % 12; k >= 0; k--) { size_t p = rand() % (s.size() + 1); if (rand() % 3) s.insert(p, 1, (char)rand()); else if (p < s.size()) s.erase(p, rand() % 5); }
        if (!(i % 5)) { s.resize(rand() % 80); for (char &c : s) c = (char)rand(); }
        if (!(i % 7)) s += "99999999999999999999-99999999999-9999999999 999999999999999999999999\n";
        Log l; l.parse(s); for (auto &e : l.ms) if (e.second < 0 || e.second > 90000000) { printf("FAIL 범위를 벗어난 시간\n"); return 1; }
        Log r; if (!r.parse(l.text()) || r.ms != l.ms) { printf("FAIL 저장 왕복\n"); return 1; } n++;
    }
    Motion m; Tracker t; i64 now = 0, sum = 0;
    for (int i = 0; i < 2000000; i++) {
        int len = rand() % 70; std::vector<unsigned char> b(len); for (auto &c : b) c = (unsigned char)rand(); if (len > 1 && rand() % 2) { b[0] = 0xDC; b[1] = 0x1E; }
        if (!(rand() % 5000)) t.idle = IDLE_S[rand() % 4] * 1000;
        i64 at = now += rand() % 9; if (!(rand() % 50)) at -= rand() % 500; int w = wacomTip(b.data(), len); bool on = w < 0 ? m.feed(b.data(), len, at) : w;
        i64 add = t.contact((void *)(size_t)(rand() % 3), on, at, rand() % 4); if (add < 0) { printf("FAIL 음수 시간\n"); return 1; } sum += add; n++;
    }
    if (sum > now) { printf("FAIL 흐른 시간보다 많이 셈\n"); return 1; }
    printf("PASS 무작위 입력 %ld건, 메모리 오류와 잘못된 시간 없음\n", n);
}
