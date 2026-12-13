// Unit tests for marker geometry and rasterising. Exit code = number of failures.
#include "../src/marker.h"
#include <initializer_list>
#include <stdio.h>
#include <stdlib.h>

static int fails, total;
#define CHECK(c) do { ++total; if (!(c)) { ++fails; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

int main() {
    static DWORD px[1024 * 1024];
    int combos = 0, asym = 0, badExtent = 0, empty = 0, offCentre = 0;
    for (int style = 0; style < StyleCount; ++style)
    for (UINT dpi : {96u, 120u, 144u, 192u, 288u})
        for (int size = 4; size <= 120; size += 4)
            for (int t = 1; t <= 12; ++t)
                for (int gap : {0, 1, 4, 13, 40})
                    for (bool dot : {false, true}) {
                        Settings s;
                        s.style = style; s.size = size; s.thickness = t; s.gap = gap; s.dot = dot;
                        const Geometry g = Measure(s, dpi);
                        ++combos;
                        if (g.extent < 1 || g.extent > 1024) { ++badExtent; continue; }
                        Rasterise(s, g, px);
                        const int e = g.extent;
                        bool any = false, sym = true;
                        for (int y = 0; y < e; ++y)
                            for (int x = 0; x < e; ++x) {
                                const DWORD v = px[y * e + x];
                                any |= v != 0;
                                sym &= v == px[y * e + e - 1 - x];
                                if (style != TShape) sym &= v == px[(e - 1 - y) * e + x] && v == px[x * e + y];
                            }
                        asym += !sym;
                        empty += !any;
                        const RECT m{-1920, 40, 0, 1120};
                        const POINT p = CentreOn(m, e);
                        const long dx = (p.x - m.left) - (m.right - p.x - e), dy = (p.y - m.top) - (m.bottom - p.y - e);
                        offCentre += labs(dx) > 1 || labs(dy) > 1;
                    }
    printf("%d style/size/thickness/gap/dot/DPI combinations\n", combos);
    CHECK(asym == 0);
    CHECK(badExtent == 0);
    CHECK(empty == 0);
    CHECK(offCentre == 0);

    Settings s;
    s.opacity = 50;
    s.color = RGB(200, 100, 50);
    const Geometry g = Measure(s, 96);
    Rasterise(s, g, px);
    const DWORD c = px[(g.extent / 2) * g.extent + g.extent / 2];
    CHECK((c >> 24) == 128);  // premultiplied alpha
    CHECK(((c >> 16) & 255) == 100);
    CHECK(((c >> 8) & 255) == 50);
    CHECK((c & 255) == 25);

    s.style = 99; s.size = -5; s.thickness = 9999; s.gap = -1; s.opacity = 0; s.color = 0xFF123456;
    Sanitise(s);
    CHECK(s.style == XShape && s.size == 4 && s.thickness == 12 && s.gap == 0 && s.opacity == 10 && s.color == 0x123456);

    // Each style draws the expected shape: samples at the centre, on an arm, above the centre and in a corner.
    auto lit = [&](int style, bool dot, int dx, int dy) {
        Settings q;
        q.style = style; q.dot = dot; q.size = 40; q.thickness = 4;
        const Geometry h = Measure(q, 96);
        Rasterise(q, h, px);
        const int x = h.extent / 2 + dx, y = h.extent / 2 + dy;
        return x >= 0 && y >= 0 && x < h.extent && y < h.extent && (px[y * h.extent + x] >> 24) == 255;
    };
    CHECK(lit(Classic, true, 0, 0) && !lit(Classic, false, 0, 0) && lit(Classic, true, 12, 0) && lit(Classic, true, 0, -12));
    CHECK(lit(TShape, true, 12, 0) && lit(TShape, true, 0, 12) && !lit(TShape, true, 0, -12));
    CHECK(lit(XShape, true, 12, 12) && lit(XShape, true, -13, 12) && !lit(XShape, true, 12, 0) && !lit(XShape, false, 0, 0));
    CHECK(lit(Circle, true, 18, 0) && lit(Circle, true, 0, -18) && !lit(Circle, true, 10, 0) && !lit(Circle, false, 0, 0));
    CHECK(lit(Dot, false, 0, 0) && !lit(Dot, true, 12, 0));
    CHECK(UsesSize(Circle) && !UsesSize(Dot) && !UsesGap(Circle) && UsesGap(XShape));

    const Settings d;
    CHECK(d.style == Classic);
    CHECK(Measure(d, 96).extent == 24);
    CHECK(Measure(d, 120).extent == 29 || Measure(d, 120).extent == 30);
    CHECK(d.display[0] == 0);
    printf("%d/%d checks passed\n", total - fails, total);
    return fails;
}
