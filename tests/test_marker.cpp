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
    for (UINT dpi : {96u, 120u, 144u, 192u, 288u})
        for (int size = 0; size <= 120; size += 3)
            for (int t = 1; t <= 12; ++t)
                for (int gap : {0, 1, 4, 13, 40})
                    for (bool dot : {false, true}) {
                        Settings s;
                        s.size = size; s.thickness = t; s.gap = gap; s.dot = dot;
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
                                sym &= v == px[y * e + e - 1 - x] && v == px[(e - 1 - y) * e + x] && v == px[x * e + y];
                            }
                        asym += !sym;
                        empty += !any;
                        const RECT m{-1920, 40, 0, 1120};
                        const POINT p = CentreOn(m, e);
                        const long dx = (p.x - m.left) - (m.right - p.x - e), dy = (p.y - m.top) - (m.bottom - p.y - e);
                        offCentre += labs(dx) > 1 || labs(dy) > 1;
                    }
    printf("%d size/thickness/gap/dot/DPI combinations\n", combos);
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

    s.size = -5; s.thickness = 9999; s.gap = -1; s.opacity = 0; s.color = 0xFF123456;
    Sanitise(s);
    CHECK(s.size == 0 && s.thickness == 12 && s.gap == 0 && s.opacity == 10 && s.color == 0x123456);

    const Settings d;
    CHECK(Measure(d, 96).extent == 24);
    CHECK(Measure(d, 120).extent == 29 || Measure(d, 120).extent == 30);
    CHECK(d.display[0] == 0);
    printf("%d/%d checks passed\n", total - fails, total);
    return fails;
}
