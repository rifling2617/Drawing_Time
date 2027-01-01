// 색 테마. 시스템(흑백)과 일곱 색이 있고, 모두 Windows의 밝은 모드와 어두운 모드를 따른다.
// 글자색은 놓이는 바탕 모두와 WCAG 대비 4.5 이상이 될 때까지 밝기를 옮겨 정한다(test_core.cpp가 모든 조합을 확인). Windows API에 의존하지 않는다.
#pragma once
#include <algorithm>
#include <cmath>
#include <initializer_list>
struct Rgb { int r, g, b; };
inline double lumOf(Rgb c) { auto f = [](int v) { double x = v / 255.; return x <= .03928 ? x / 12.92 : pow((x + .055) / 1.055, 2.4); }; return .2126 * f(c.r) + .7152 * f(c.g) + .0722 * f(c.b); }
inline double contrast(Rgb a, Rgb b) { double x = lumOf(a), y = lumOf(b); return (std::max(x, y) + .05) / (std::min(x, y) + .05); }
inline Rgb hsl(double h, double s, double l) {
    auto f = [&](double n) { double k = fmod(n + h / 30, 12), a = s * std::min(l, 1 - l); return (int)lround(255 * (l - a * std::max(-1., std::min(std::min(k - 3, 9 - k), 1.)))); }; return { f(0), f(8), f(4) };
}
inline Rgb readable(double h, double s, double l, double step, std::initializer_list<Rgb> on) {      // 모든 바탕에서 읽힐 때까지 밝기를 step씩 옮긴다
    for (;; l += step) { Rgb c = hsl(h, s, std::max(0., std::min(1., l))); bool ok = true; for (Rgb b : on) ok &= contrast(c, b) >= 4.6; if (ok || l <= 0 || l >= 1) return c; }
}
// bg 바탕, fill 칸, hov 가리킨 칸, pale 고른 칸, edge 경계선, off 꺼진 스위치, ink 본문, tx 설명, sub 흐린 글자, acc 강조색 면, onAcc 그 위의 글자, accHot 가리킨 강조색 면, accTx 강조색 글자, bar 막대, barHot 가리킨 막대, tip 설명 풍선, red 작은 시간의 숫자
struct Palette { Rgb bg, fill, hov, pale, edge, off, ink, tx, sub, acc, onAcc, accHot, accTx, bar, barHot, tip, red; };
enum { THEME_SYSTEM, THEME_N = 8 };
inline Palette palette(int theme, bool dark) {
    // 색상, 채도, 밝은 모드의 강조색 밝기, 어두운 모드의 강조색 밝기(눈이 부시지 않게 낮춘다)
    static const struct { double h, s, l, d; } T[THEME_N] = { { 0, 0, .13, .74 }, { 356, .70, .50, .46 }, { 24, .88, .52, .44 }, { 46, .94, .52, .42 }, { 145, .58, .36, .36 }, { 217, .78, .48, .48 }, { 232, .58, .33, .46 }, { 272, .56, .48, .50 } };
    auto t = T[theme]; const double h = t.h, k = theme ? 1 : 0; Palette p;
    if (dark) {
        p.bg = hsl(h, .16 * k, .095); p.fill = hsl(h, .16 * k, .145); p.hov = hsl(h, .17 * k, .195); p.pale = hsl(h, .36 * k, .205); p.edge = hsl(h, .16 * k, .33); p.off = hsl(h, .10 * k, .36);
        p.ink = hsl(h, .14 * k, .87); p.tx = hsl(h, .10 * k, .76); p.sub = readable(h, .10 * k, .58, .01, { p.bg, p.fill, p.hov, p.pale }); p.accTx = readable(h, t.s * .85, theme ? .55 : .84, .01, { p.bg, p.fill, p.hov, p.pale });
        p.acc = hsl(h, t.s * .85, t.d); p.accHot = hsl(h, t.s * .85, t.d + .06); p.bar = hsl(h, .38 * k, theme ? .27 : .30); p.barHot = hsl(h, .38 * k, theme ? .31 : .34); p.tip = hsl(h, .14 * k, .26); p.red = { 255, 128, 128 };
    } else {
        p.bg = theme ? hsl(h, .70, .985) : Rgb{ 255, 255, 255 }; p.fill = hsl(h, .48 * k, .948); p.hov = hsl(h, .46 * k, .91); p.pale = hsl(h, (theme == 4 ? .50 : .78) * k, theme ? .905 : .89); p.edge = hsl(h, .30 * k, .76); p.off = hsl(h, .14 * k, .80);
        p.ink = hsl(h, .35 * k, .11); p.tx = hsl(h, .18 * k, .30); p.sub = readable(h, .14 * k, .44, -.01, { p.bg, p.fill, p.hov, p.pale }); p.accTx = readable(h, t.s, theme ? .50 : .18, -.01, { p.bg, p.fill, p.hov, p.pale });
        p.acc = hsl(h, t.s, t.l); p.accHot = hsl(h, t.s, t.l - (theme ? .07 : -.12)); p.bar = hsl(h, (theme == 4 ? .44 : .72) * k, theme == 4 ? .74 : .80); p.barHot = hsl(h, (theme == 4 ? .44 : .72) * k, theme == 4 ? .67 : .73); p.tip = hsl(h, .18 * k, .24); p.red = { 200, 20, 20 };
    }
    const Rgb w = { 255, 255, 255 }, b = { 20, 20, 22 }; p.onAcc = std::min(contrast(w, p.acc), contrast(w, p.accHot)) >= 4.5 ? w : b;
    while (std::min(contrast(p.onAcc, p.acc), contrast(p.onAcc, p.accHot)) < 4.5) { double d = p.onAcc.r > 99 ? -.01 : .01; t.l += d; t.d += d; double s = dark ? t.s * .85 : t.s, l = dark ? t.d : t.l; p.acc = hsl(h, s, l); p.accHot = hsl(h, s, l + (dark ? .06 : theme ? -.07 : .12)); }
    return p;
}
