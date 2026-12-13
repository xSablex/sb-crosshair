// SB | Crosshair - settings model and marker rasteriser (no window code, unit tested).
#pragma once
#include <windows.h>
#include <stdlib.h>

constexpr wchar_t kVersion[] = L"1.0.0";

enum Style { Classic, Dot, Circle, TShape, XShape, StyleCount };
constexpr const wchar_t* kStyleNames[StyleCount] = {L"Classic", L"Dot", L"Circle", L"T-shape", L"X"};

struct Settings {
    int style = Classic;
    COLORREF color = RGB(255, 45, 70);
    int size = 24;        // full marker width, in 96-DPI units; not used by Dot
    int thickness = 2;    // 96-DPI units; a Dot is twice this wide
    int gap = 4;          // clear space around the centre, 96-DPI units; not used by Dot or Circle
    int opacity = 100;    // percent
    bool dot = true;      // centre dot; not used by Dot
    bool visible = true;
    bool animations = true;  // settings-window lighting and transitions
    wchar_t display[CCHDEVICENAME] = L"";  // empty = Windows primary display
};

struct Range { int lo, hi; };
constexpr Range kStyle{0, StyleCount - 1}, kSize{4, 120}, kThickness{1, 12}, kGap{0, 40}, kOpacity{10, 100};

inline int Min(int a, int b) { return a < b ? a : b; }
inline int Max(int a, int b) { return a > b ? a : b; }
inline int Clamp(int v, Range r) { return Max(r.lo, Min(v, r.hi)); }

inline bool UsesSize(int style) { return style != Dot; }
inline bool UsesGap(int style) { return style != Dot && style != Circle; }

inline void Sanitise(Settings& s) {
    s.style = Clamp(s.style, kStyle);
    s.size = Clamp(s.size, kSize);
    s.thickness = Clamp(s.thickness, kThickness);
    s.gap = Clamp(s.gap, kGap);
    s.opacity = Clamp(s.opacity, kOpacity);
    s.color &= 0xFFFFFF;
}

// Marker geometry in physical pixels. The bitmap is extent x extent, centred on the marker's centre.
struct Geometry {
    int extent;     // bitmap side
    int thickness;  // line width
    int arm;        // bitmap edge to centre block
    int gap;        // clear pixels between centre block and each arm
    int dot;        // centre-dot side, same parity as thickness; 0 = none
};

inline int ScalePx(int v, UINT dpi) { return MulDiv(v, (int)dpi, 96); }

inline Geometry Measure(const Settings& s, UINT dpi) {
    Geometry g{};
    g.thickness = Max(1, ScalePx(s.thickness, dpi));
    if (s.style == Dot) {
        g.extent = 2 * g.thickness;
        return g;
    }
    g.dot = s.dot ? g.thickness + 2 * Max(1, ScalePx(1, dpi)) : 0;
    g.arm = Max(1, (ScalePx(s.size, dpi) - g.thickness) / 2);
    g.arm = Max(g.arm, (g.dot - g.thickness) / 2);
    g.gap = UsesGap(s.style) ? Min(ScalePx(s.gap, dpi), g.arm - 1) : 0;
    // Diagonal arms lose more of their length to thick lines, so always leave at least a pixel of each.
    if (s.style == XShape) g.gap = Max(0, Min(g.gap, (160 * g.arm - 33 * g.thickness - 113) / 113));
    g.extent = 2 * g.arm + g.thickness;
    return g;
}

// How much of a pixel the marker covers, 0-16. Curves and diagonals use 4x4 samples, measured in
// eighths of a pixel from the exact centre, so every result is an integer and stays symmetric.
inline int Coverage(int style, const Geometry& g, int x, int y) {
    const int c0 = g.arm, c1 = g.arm + g.thickness;  // centre block [c0, c1)
    const int d0 = c0 - (g.dot - g.thickness) / 2, d1 = d0 + g.dot;
    if (g.dot && x >= d0 && x < d1 && y >= d0 && y < d1) return 16;

    if (style == Classic || style == TShape) {
        auto onArm = [&](int along, int across) {
            if (across < c0 || across >= c1) return false;
            return g.gap == 0 || along < c0 - g.gap || along >= c1 + g.gap;
        };
        return onArm(x, y) || (onArm(y, x) && (style == Classic || y >= c0)) ? 16 : 0;
    }

    const int e = g.extent, t = g.thickness;
    const int outer = 4 * e, inner = style == Circle ? Max(0, outer - 8 * t) : 0;
    const int clear = 4 * t + 8 * g.gap, reach = 8 * e - 5657 * t / 1000;
    int hits = 0;
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i) {
            const int sx = 8 * x + 2 * i + 1 - 4 * e, sy = 8 * y + 2 * j + 1 - 4 * e;
            if (style == XShape) {
                // u and v run along the two diagonals, scaled by sqrt(2).
                const int u = abs(sx + sy), v = abs(sx - sy);
                auto onLine = [&](int across, int along) {
                    return across * across <= 32 * t * t && along <= Max(reach, 4 * t) &&
                           (g.gap == 0 || along * along >= 2 * clear * clear);
                };
                hits += onLine(u, v) || onLine(v, u);
            } else {
                const int r2 = sx * sx + sy * sy;
                hits += r2 <= outer * outer && r2 >= inner * inner;
            }
        }
    return hits;
}

// Writes extent*extent premultiplied BGRA pixels.
inline void Rasterise(const Settings& s, const Geometry& g, DWORD* px) {
    const DWORD alpha = (DWORD)(s.opacity * 255 + 50) / 100;
    for (int y = 0; y < g.extent; ++y)
        for (int x = 0; x < g.extent; ++x) {
            const DWORD a = alpha * (DWORD)Coverage(s.style, g, x, y) / 16;
            px[y * g.extent + x] = (a << 24) | ((GetRValue(s.color) * a / 255) << 16) |
                                   ((GetGValue(s.color) * a / 255) << 8) | (GetBValue(s.color) * a / 255);
        }
}

// Top-left position that centres the marker on a monitor rectangle.
inline POINT CentreOn(const RECT& m, int extent) {
    return {m.left + (m.right - m.left - extent) / 2, m.top + (m.bottom - m.top - extent) / 2};
}
