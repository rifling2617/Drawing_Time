// 시간 계산과 펜 움직임 판정. Windows API에 의존하지 않아 어디서나 단위 테스트할 수 있다.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <cwchar>
#include <vector>

typedef int64_t i64;
const i64 HOLD_MS = 300;             // 신호가 이만큼 끊기면 뗀 것으로 본다
const int IDLE_S[] = { 0, 3, 10, 30 };   // 뗀 뒤 타이머가 계속 가는 시간으로 고를 수 있는 초. 0은 떼는 즉시
const int IDLE_DEF = 10;             // 고르지 않은 사람의 기본값. 바꾸려면 여기만 고친다(IDLE_S 안의 값)
const i64 GOAL_MS = 20 * 60000;      // 목표 간격: 20, 40, 60분...

// ---- 날짜 (1970-01-01부터의 일수) ----
inline int dayOf(int y, int m, int d) {
    y -= m <= 2; int era = (y >= 0 ? y : y - 399) / 400; unsigned yoe = y - era * 400;
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + (int)(yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}
inline void civil(int z, int &y, int &m, int &d) {
    z += 719468; int era = (z >= 0 ? z : z - 146096) / 146097; unsigned doe = z - era * 146097;
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153; d = doy - (153 * mp + 2) / 5 + 1; m = mp < 10 ? mp + 3 : mp - 9;
    y = (int)yoe + era * 400 + (m <= 2);
}
inline int weekStart(int day) { return day - (day + 3) % 7; }     // 월요일
inline int monthStart(int day) { int y, m, d; civil(day, y, m, d); return day - d + 1; }
inline int monthDays(int day) { int y, m, d; civil(day, y, m, d); return (m == 12 ? dayOf(y + 1, 1, 1) : dayOf(y, m + 1, 1)) - dayOf(y, m, 1); }

// ---- 날짜별 기록 ----
struct Log {
    std::map<int, i64> ms;
    i64 day(int d) const { auto i = ms.find(d); return i == ms.end() ? 0 : i->second; }
    i64 sum(int from, int n) const { i64 s = 0; for (auto i = ms.lower_bound(from); i != ms.end() && i->first < from + n; ++i) s += i->second; return s; }
    i64 week(int d) const { return sum(weekStart(d), 7); }
    i64 month(int d) const { return sum(monthStart(d), monthDays(d)); }
    std::string text() const {
        std::string s; char b[64];
        for (auto &e : ms) { int y, m, d; civil(e.first, y, m, d); snprintf(b, sizeof b, "%04d-%02d-%02d %lld\n", y, m, d, (long long)(e.second / 1000)); s += b; }
        return s;
    }
    bool parse(const std::string &s) {               // 읽지 못한 줄이 하나라도 있으면 false
        bool all = true;
        for (size_t p = 0; p < s.size();) {
            size_t e = s.find('\n', p); if (e == std::string::npos) e = s.size();
            int y, m, d, end = 0; long long v; std::string l = s.substr(p, e - p); if (!l.empty() && l.back() == '\r') l.pop_back();
            // 줄 전체가 형식에 맞을 때만 읽는다. 뒤에 다른 글자가 붙었거나(두 줄이 붙은 경우) 없는 날짜면 손상으로 본다
            if (sscanf(l.c_str(), "%4d-%2d-%2d %6lld%n", &y, &m, &d, &v, &end) == 4 && (size_t)end == l.size() && y > 1999 && y < 3000 && m > 0 && m < 13 && d > 0 && d <= monthDays(dayOf(y, m, 1)) && v >= 0 && v <= 90000)
                ms[dayOf(y, m, d)] = v * 1000;
            else if (!l.empty()) all = false;
            p = e + 1;
        }
        return all;
    }
};

template <int N> int pickOr(const int (&list)[N], unsigned v, int def) { for (int s : list) if ((unsigned)s == v) return s; return def; }
inline int idleSec(unsigned v) { return pickOr(IDLE_S, v, IDLE_DEF); }     // 저장된 값이 이상하면 기본값

// ---- 타이머: 그림 프로그램이 앞에 있고, 펜이 닿은 채 그리는 동안과 뗀 뒤 idle만큼 오른다 ----
// 펜이 닿거나 떨어지는 신호가 올 때마다 그 순간까지의 시간을 더하므로, idle이 0이면 떼는 그 자리에서 멈춘다.
// 다른 창으로 넘어가면 기다리던 시간을 버린다. 돌아와도 다시 그을 때까지 오르지 않는다.
// 여러 장치가 같은 펜을 알릴 수 있어 장치별로 기억한다.
struct Tracker {
    i64 idle = 0, touched = -1;                      // 뗀 뒤 더 셀 시간, 마지막으로 닿아 있던 시각(-1이면 기다리지 않는 중)
    i64 last = -1; bool counting = false; std::map<const void *, i64> down;      // 닿아 있는 장치와 마지막 신호 시각
    i64 advance(i64 now, bool front) {               // 지난 호출부터 지금까지 그린 시간
        i64 from = last < 0 ? now : last, end = from; last = std::max(last, now);
        for (auto i = down.begin(); i != down.end();) { end = std::max(end, std::min(now, i->second + HOLD_MS)); if (now - i->second > HOLD_MS) i = down.erase(i); else ++i; }
        if (!front) touched = -1;
        if (touched >= 0) { end = std::max(end, std::min(now, touched + idle)); if (now - touched >= idle) touched = -1; }
        counting = front && (!down.empty() || touched >= 0);
        return front ? end - from : 0;
    }
    i64 contact(const void *who, bool on, i64 now, bool front) {
        i64 add = advance(now, front);
        bool was = on && front; if (was) down[who] = now; else was = down.erase(who);      // 띄운 펜도 "떨어짐"을 계속 보내므로, 닿아 있다가 뗀 순간만 기다리기를 시작한다
        if (was && front && idle) touched = std::max(touched, now);
        counting = front && (!down.empty() || touched >= 0); return add;
    }
};

// ---- 와콤 드라이버의 전용 펜 신호(보고 0xDC, 종류 0x1E). 근거: Ghost Pen 개발 노트, Intuos Pro M(056A:03F7) ----
// 넷째 바이트: 0x40 유효한 좌표, 0x01 펜촉이 닿음. 다른 형식이면 -1을 돌려주고 움직임 판정에 맡긴다.
inline int wacomTip(const unsigned char *p, int len) {
    return len < 21 || p[0] != 0xDC || p[1] != 0x1E ? -1 : (p[3] & 0x41) == 0x41;
}

// ---- 접촉 신호를 해석할 수 없는 태블릿용 움직임 판정 ----
// 태블릿 위에 올려 둔 펜도 좌표가 조금씩 떨리며 보고를 계속 보낸다.
// 0.25초 동안 한 바이트가 가진 서로 다른 값의 수로 "떨림"과 "움직임"을 나눈다. 값 자체는 남기지 않는다.
struct Motion {
    static const int N = 24, DISTINCT = 10; static const i64 WIN = 250;
    unsigned char seen[N][32], prev[N], step[N]; bool counter[N]; int cnt[N], reports = 0; i64 start = -1;
    void reset(i64 now) { memset(seen, 0, sizeof seen); memset(cnt, 0, sizeof cnt); for (bool &c : counter) c = true; reports = 0; start = now; }
    bool feed(const unsigned char *p, int len, i64 now) {      // 이번 보고로 움직임이 확인되면 true
        if (len > N) len = N;
        if (start < 0 || now - start > WIN) reset(now);
        bool moving = false;
        for (int i = 0; i < len; i++) {
            unsigned char v = p[i], bit = 1 << (v & 7);
            if (!(seen[i][v >> 3] & bit)) { seen[i][v >> 3] |= bit; cnt[i]++; }
            if (reports == 1) step[i] = v - prev[i];
            else if (reports > 1 && (unsigned char)(v - prev[i]) != step[i]) counter[i] = false;   // 일정하게 늘면 순번
            prev[i] = v;
            moving |= cnt[i] >= DISTINCT && !counter[i];
        }
        reports++;
        return moving;
    }
};

// ---- GitHub의 최신 릴리스 답에서 버전 번호를 읽는다. "v13" 형식이 아니면 0 ----
// 문자열 값 안의 따옴표는 \"로 적히므로 "tag_name"은 진짜 항목 이름에만 맞는다
inline int latestVersion(const std::string &json) {
    size_t p = json.find("\"tag_name\""); int v = 0, end = 0; if (p == std::string::npos) return 0;
    return sscanf(json.c_str() + p + 10, " : \"v%5d%n", &v, &end) == 1 && end && json[p + 10 + end] == '"' && v > 0 ? v : 0;
}

// ---- 명언 순서: 날마다 새로 섞고, 고른 시간마다 다음 것. 한 바퀴를 다 돌기 전에는 겹치지 않는다 ----
const int DAY_MIN = 24 * 60, QUOTE_MINS[] = { 10, 30, 60, DAY_MIN }, QUOTE_DEF = 10;      // 고를 수 있는 분과 기본값
inline int quoteMin(unsigned v) { return pickOr(QUOTE_MINS, v, QUOTE_DEF); }
inline void quoteOrder(int day, int round, int n, int *out) {
    uint64_t s = (uint64_t)(uint32_t)day * 1000003u + (uint32_t)round;
    auto rnd = [&s]() { s += 0x9E3779B97F4A7C15ull; uint64_t z = s; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return z ^ (z >> 31); };
    for (int i = 0; i < n; i++) out[i] = i;
    for (int i = n - 1; i > 0; i--) { int j = (int)(rnd() % (uint64_t)(i + 1)), t = out[i]; out[i] = out[j]; out[j] = t; }
}
inline int quoteAt(int day, int slot, int n, int every = QUOTE_DEF) {       // slot: 그날 0시부터 every분 단위 번호
    if (every >= DAY_MIN) { slot += day; day = -1; }      // 하루에 하나면 날짜를 번호로 삼아 한 바퀴를 이어서 돈다
    std::vector<int> a(n), b(n); quoteOrder(day, slot / n, n, a.data());
    const int last = DAY_MIN / every - 1; int pd = slot >= n ? day : day - 1, ps = slot >= n ? slot / n * n - 1 : last;
    quoteOrder(pd, ps / n, n, b.data());             // 바퀴나 날짜가 바뀌는 순간 같은 명언이 이어지지 않게 한다
    if (a[0] == b[ps % n]) { int t = a[0]; a[0] = a[1]; a[1] = t; }
    return a[slot % n];
}

// 화면에 보이는 시간. 1분이 안 되면 초로 적어, 그린 적이 있는 날이 "0분"으로 보이지 않게 한다
inline i64 shownTime(i64 ms) { return ms <= 0 ? 0 : ms < 60000 ? std::max((i64)1, ms / 1000) : 60 + ms / 60000; }      // hm()의 글이 바뀔 때만 달라지는 번호
inline std::wstring hm(i64 ms) {                         // "2시간 14분", "45초"
    wchar_t b[48]; long long m = ms / 60000;
    if (ms > 0 && !m) swprintf(b, 48, L"%lld초", (long long)shownTime(ms));
    else if (m < 60) swprintf(b, 48, L"%lld분", m);
    else if (m % 60) swprintf(b, 48, L"%lld시간 %lld분", m / 60, m % 60);
    else swprintf(b, 48, L"%lld시간", m / 60);
    return b;
}
