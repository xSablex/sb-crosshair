// SB | Crosshair - settings model and marker rasteriser (no window code, unit tested).
#pragma once
#include <windows.h>

constexpr wchar_t kVersion[] = L"1.0.0";

struct Settings {
    COLORREF color = RGB(255, 45, 70);
    int size = 24;        // full marker length, in 96-DPI units; 0 = dot only
    int thickness = 2;    // 96-DPI units
    int gap = 4;          // clear space either side of the centre, 96-DPI units
    int opacity = 100;    // percent
    bool dot = true;
    bool visible = true;
    wchar_t display[CCHDEVICENAME] = L"";  // empty = Windows primary display
};

struct Range { int lo, hi; };
constexpr Range kSize{0, 120}, kThickness{1, 12}, kGap{0, 40}, kOpacity{10, 100};

inline int Min(int a, int b) { return a < b ? a : b; }
inline int Max(int a, int b) { return a > b ? a : b; }
inline int Clamp(int v, Range r) { return Max(r.lo, Min(v, r.hi)); }

inline void Sanitise(Settings& s) {
    s.size = Clamp(s.size, kSize);
    s.thickness = Clamp(s.thickness, kThickness);
    s.gap = Clamp(s.gap, kGap);
    s.opacity = Clamp(s.opacity, kOpacity);
    s.color &= 0xFFFFFF;
}

// Marker geometry in physical pixels. The bitmap is extent x extent and symmetric.
struct Geometry {
    int extent;     // bitmap side
    int thickness;  // line width
    int arm;        // bitmap edge to centre block
    int gap;        // clear pixels between centre block and each arm
    int dot;        // dot side, same parity as thickness; 0 = none
    bool lines;
};

inline int ScalePx(int v, UINT dpi) { return MulDiv(v, (int)dpi, 96); }

inline Geometry Measure(const Settings& s, UINT dpi) {
    Geometry g{};
    g.thickness = Max(1, ScalePx(s.thickness, dpi));
    g.lines = s.size > 0;
    g.dot = (s.dot || !g.lines) ? g.thickness + 2 * Max(1, ScalePx(1, dpi)) : 0;
    const int dotArm = g.dot ? (g.dot - g.thickness) / 2 : 0;
    g.arm = g.lines ? Max(1, (ScalePx(s.size, dpi) - g.thickness) / 2) : 0;
    g.arm = Max(g.arm, dotArm);
    g.gap = g.lines ? Min(ScalePx(s.gap, dpi), g.arm - 1) : 0;
    g.extent = 2 * g.arm + g.thickness;
    return g;
}

// Writes extent*extent premultiplied BGRA pixels.
inline void Rasterise(const Settings& s, const Geometry& g, DWORD* px) {
    const DWORD a = (DWORD)(s.opacity * 255 + 50) / 100;
    const DWORD ink = (a << 24) | ((GetRValue(s.color) * a / 255) << 16) |
                      ((GetGValue(s.color) * a / 255) << 8) | (GetBValue(s.color) * a / 255);
    const int c0 = g.arm, c1 = g.arm + g.thickness;  // centre block [c0, c1)
    const int d0 = c0 - (g.dot - g.thickness) / 2, d1 = d0 + g.dot;
    auto onArm = [&](int along, int across) {
        if (!g.lines || across < c0 || across >= c1) return false;
        if (g.gap == 0) return true;
        return along < c0 - g.gap || along >= c1 + g.gap;
    };
    for (int y = 0; y < g.extent; ++y)
        for (int x = 0; x < g.extent; ++x) {
            const bool inDot = g.dot && x >= d0 && x < d1 && y >= d0 && y < d1;
            px[y * g.extent + x] = (inDot || onArm(x, y) || onArm(y, x)) ? ink : 0;
        }
}

// Top-left position that centres the marker on a monitor rectangle.
inline POINT CentreOn(const RECT& m, int extent) {
    return {m.left + (m.right - m.left - extent) / 2, m.top + (m.bottom - m.top - extent) / 2};
}
