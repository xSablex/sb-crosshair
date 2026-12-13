// SB | Crosshair - settings window. Included once, by main.cpp, inside its anonymous namespace.
// Every control is a standard Windows control (so keyboard and screen-reader support still work);
// ControlProc only replaces how it is painted.

constexpr int kClientW = 440, kClientH = 612;

int Px(int v) { return ScalePx(v, GetDpiForWindow(gSettings)); }

// ---- animation: a timer that runs only while something on screen is still changing ---------------

struct Anim { float hover, select; };
Anim gAnim[IdLast];
int gHot;                     // control under the mouse, 0 = none
bool gMouseIn, gTicking;
float gGlowX, gGlowY, gGlowA;  // current light position and strength
int gMouseX, gMouseY;
int gGlowR;

// A 32-bit bitmap that is kept and reused, so animation frames allocate nothing.
struct Surface {
    HDC dc = nullptr;
    HBITMAP bmp = nullptr;
    HGDIOBJ old = nullptr;
    DWORD* bits = nullptr;
    void Free() {
        if (dc) { SelectObject(dc, old); DeleteObject(bmp); DeleteDC(dc); }
        dc = nullptr;
        bits = nullptr;
    }
    void Create(int w, int h) {
        Free();
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        dc = CreateCompatibleDC(nullptr);
        bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, (void**)&bits, nullptr, 0);
        old = SelectObject(dc, bmp);
    }
};
Surface gGlow, gBack, gScratch;  // the light, the window background with the light on it, one control's drawing
bool gBackStale = true;
bool gAboutPage;

bool IsPresetColor() {
    for (const auto& s : kSwatches) if (s.color == gS.color) return true;
    return false;
}

bool IsSelected(int id) {
    if (id >= IdSwatch && id < IdSwatch + kSwatchCount) return kSwatches[id - IdSwatch].color == gS.color;
    if (id >= IdStyle && id < IdStyle + StyleCount) return id - IdStyle == gS.style;
    if (id == IdAnimate) return gS.animations;
    return id == IdCustom ? !IsPresetColor() : id == IdDot ? gS.dot : id == IdVisible && gS.visible;
}

bool MotionAllowed() {  // Our own option, and the Windows setting: Accessibility > Visual effects > Animation effects
    if (!gS.animations) return false;
    BOOL on = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0);
    return on;
}

void StopAnimation() {
    if (gSettings) KillTimer(gSettings, kAnimTimer);
    gTicking = false;
}

// Moves v towards target; returns true if it changed.
bool Ease(float& v, float target, float rate, float snap) {
    if (v == target) return false;
    v += (target - v) * rate;
    if (fabsf(target - v) < snap) v = target;
    return true;
}

void StepAnimation(bool jump) {
    bool moving = false;
    for (int id = IdSwatch; id < IdLast; ++id) {
        HWND c = GetDlgItem(gSettings, id);
        if (!c) continue;
        const bool a = Ease(gAnim[id].hover, gHot == id ? 1.f : 0.f, jump ? 1.f : .42f, .02f);
        const bool b = Ease(gAnim[id].select, IsSelected(id) ? 1.f : 0.f, jump ? 1.f : .42f, .02f);
        if (a || b) { moving = true; InvalidateRect(c, nullptr, FALSE); }
    }
    const RECT was{(int)gGlowX - gGlowR, (int)gGlowY - gGlowR, (int)gGlowX + gGlowR, (int)gGlowY + gGlowR};
    bool glow = false;
    if (jump) {
        glow = gGlowA != 0;
        gGlowA = 0;  // No moving light when animations are off.
    } else {
        glow |= Ease(gGlowX, (float)gMouseX, .4f, .5f);
        glow |= Ease(gGlowY, (float)gMouseY, .4f, .5f);
        glow |= Ease(gGlowA, gMouseIn ? 1.f : 0.f, .2f, .01f);
    }
    if (glow) {
        // Repaint only where the light was or is now. The preview is opaque, so it is never affected.
        gBackStale = true;
        const RECT now{(int)gGlowX - gGlowR, (int)gGlowY - gGlowR, (int)gGlowX + gGlowR, (int)gGlowY + gGlowR};
        RECT area, r, hit;
        UnionRect(&area, &was, &now);
        InvalidateRect(gSettings, &area, FALSE);
        for (int id = IdSwatch; id < IdLast; ++id) {
            HWND c = GetDlgItem(gSettings, id);
            if (!c) continue;
            GetWindowRect(c, &r);
            MapWindowPoints(nullptr, gSettings, (POINT*)&r, 2);
            if (IntersectRect(&hit, &r, &area)) InvalidateRect(c, nullptr, FALSE);
        }
    }
    if (!moving && !glow) StopAnimation();
}

void StartAnimation() {
    if (!gSettings) return;
    if (!IsWindowVisible(gSettings) || IsIconic(gSettings) || !MotionAllowed()) {
        StopAnimation();
        StepAnimation(true);
    } else if (!gTicking) {
        gTicking = SetTimer(gSettings, kAnimTimer, 30, nullptr) != 0;
    }
}

// Records a mouse move over the window or one of its controls.
void OnMouse(HWND over, LPARAM lp) {
    POINT p{(short)LOWORD(lp), (short)HIWORD(lp)};
    MapWindowPoints(over, gSettings, &p, 1);
    if (!gMouseIn && gGlowA == 0) { gGlowX = (float)p.x; gGlowY = (float)p.y; }
    gMouseX = p.x;
    gMouseY = p.y;
    gMouseIn = true;
    gHot = over == gSettings ? 0 : GetDlgCtrlID(over);
    TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, over, 0};
    TrackMouseEvent(&t);
    StartAnimation();
}

void OnMouseLeave(HWND from) {
    if (from == gSettings || gHot == GetDlgCtrlID(from)) gHot = 0;
    gMouseIn = false;
    StartAnimation();
}

// Creates the drawing surfaces and renders the light, a soft burgundy disc. Once per DPI change.
void MakeSurfaces() {
    gGlowR = Px(210);
    gGlow.Create(2 * gGlowR, 2 * gGlowR);
    gBack.Create(Px(kClientW), Px(kClientH));
    gScratch.Create(Px(kClientW), Px(kClientH));
    gBackStale = true;
    if (!gGlow.bits) return;
    DWORD* px = gGlow.bits;
    const float rr = (float)gGlowR * gGlowR;
    for (int y = 0; y < 2 * gGlowR; ++y)
        for (int x = 0; x < 2 * gGlowR; ++x) {
            const float dx = x + .5f - gGlowR, dy = y + .5f - gGlowR;
            const float f = Maxf(0.f, 1.f - (dx * dx + dy * dy) / rr);
            const DWORD a = (DWORD)(f * f * 100.f);
            px[y * 2 * gGlowR + x] = (a << 24) | ((GetRValue(kGlow) * a / 255) << 16) |
                                     ((GetGValue(kGlow) * a / 255) << 8) | (GetBValue(kGlow) * a / 255);
        }
}

// ---- painting ------------------------------------------------------------------------------------

COLORREF Mix(COLORREF a, COLORREF b, float t) {
    auto m = [t](int x, int y) { return (int)(x + (y - x) * t + .5f); };
    return RGB(m(GetRValue(a), GetRValue(b)), m(GetGValue(a), GetGValue(b)), m(GetBValue(a), GetBValue(b)));
}

void Fill(HDC dc, const RECT& r, COLORREF c) {
    SetDCBrushColor(dc, c);
    FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}

void Box(HDC dc, const RECT& r, COLORREF fill, COLORREF edge, int width, int radius) {
    HPEN pen = CreatePen(PS_INSIDEFRAME, width, edge);
    HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, fill);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(pen);
}

void DrawMarker(HDC dc, const RECT& r, const Settings& s, UINT dpi) {
    const MarkerBitmap m(s, dpi);
    if (!m.ok()) return;
    const int e = m.g.extent;
    const BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    GdiAlphaBlend(dc, (r.left + r.right - e) / 2, (r.top + r.bottom - e) / 2, e, e, m.dc, 0, 0, e, e, blend);
}

void ComposeBackground() {
    const RECT all{0, 0, Px(kClientW), Px(kClientH)}, band{0, 0, all.right, Px(48)};
    Fill(gBack.dc, all, kBg);
    Fill(gBack.dc, band, kBurgundy);
    const BYTE a = (BYTE)(gGlowA * 255.f);
    if (a) {
        const BLENDFUNCTION blend{AC_SRC_OVER, 0, a, AC_SRC_ALPHA};
        GdiAlphaBlend(gBack.dc, (int)gGlowX - gGlowR, (int)gGlowY - gGlowR, 2 * gGlowR, 2 * gGlowR,
                      gGlow.dc, 0, 0, 2 * gGlowR, 2 * gGlowR, blend);
    }
    GdiFlush();
    gBackStale = false;
}

// One WM_PAINT: starts from the window background at that position, then copies the result to the screen.
struct Paint {
    HWND w;
    PAINTSTRUCT ps;
    RECT r;
    HDC dc = gScratch.dc;
    explicit Paint(HWND win) : w(win) {
        BeginPaint(w, &ps);
        GetClientRect(w, &r);
        if (gBackStale) ComposeBackground();
        POINT o{0, 0};
        MapWindowPoints(w, gSettings, &o, 1);
        BitBlt(dc, 0, 0, r.right, r.bottom, gBack.dc, o.x, o.y, SRCCOPY);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, kText);
        SelectObject(dc, gFont);
    }
    ~Paint() {
        const RECT& c = ps.rcPaint;
        BitBlt(ps.hdc, c.left, c.top, c.right - c.left, c.bottom - c.top, dc, c.left, c.top, SRCCOPY);
        SelectObject(dc, GetStockObject(SYSTEM_FONT));  // so gFont can be deleted on a DPI change
        EndPaint(w, &ps);
    }
    Paint(const Paint&) = delete;
    Paint& operator=(const Paint&) = delete;
};

void DrawSlider(HWND c, int id, HDC dc) {
    const bool on = IsWindowEnabled(c);
    const float hover = on ? gAnim[id].hover : 0;
    RECT ch, th;
    SendMessageW(c, TBM_GETCHANNELRECT, 0, (LPARAM)&ch);
    SendMessageW(c, TBM_GETTHUMBRECT, 0, (LPARAM)&th);
    const int mid = (th.top + th.bottom) / 2;
    ch.top = mid - Px(2);
    ch.bottom = mid + Px(2);
    Fill(dc, ch, kEdge);
    ch.right = (th.left + th.right) / 2;
    Fill(dc, ch, on ? kAccent : kEdge);
    const bool focus = GetFocus() == c;
    Box(dc, th, on ? Mix(RGB(214, 216, 224), RGB(255, 255, 255), hover) : kEdge,
        focus ? kAccent : on ? Mix(kText, kAccent, hover) : kEdge, focus ? Px(2) : 1, Px(6));
}

void DrawStyleTile(HWND c, int id, HDC dc, RECT r, bool focus) {
    const Anim& a = gAnim[id];
    // Dark colours get a lighter tile so the preview stays visible.
    const bool darkInk = GetRValue(gS.color) + GetGValue(gS.color) + GetBValue(gS.color) < 150;
    const COLORREF base = darkInk ? RGB(116, 120, 132) : kPanel;
    Box(dc, r, Mix(Mix(base, kGlow, a.hover * .35f), darkInk ? base : kBurgundy, a.select),
        focus ? kText : Mix(Mix(kEdge, kAccent, a.hover * .6f), kAccent, a.select),
        focus || a.select > .5f ? Px(2) : 1, Px(10));
    Settings s = gS;
    s.style = id - IdStyle;
    s.size = Min(s.size, 28);
    s.thickness = Min(s.thickness, 5);
    s.gap = Min(s.gap, 6);
    const RECT art{r.left, r.top, r.right, r.bottom - Px(18)};
    DrawMarker(dc, art, s, GetDpiForWindow(c));
    RECT text{r.left, r.bottom - Px(22), r.right, r.bottom - Px(4)};
    SetTextColor(dc, darkInk ? RGB(255, 255, 255) : Mix(kMuted, kText, Maxf(a.hover, a.select)));
    DrawTextW(dc, kStyleNames[id - IdStyle], -1, &text, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
}

void DrawButton(HWND c, int id, HDC dc, RECT r) {
    const bool focus = GetFocus() == c, on = IsWindowEnabled(c);
    const bool down = SendMessageW(c, BM_GETSTATE, 0, 0) & BST_PUSHED;
    const Anim& a = gAnim[id];
    wchar_t text[96];
    GetWindowTextW(c, text, ARRAYSIZE(text));
    if (id >= IdStyle && id < IdStyle + StyleCount) {
        DrawStyleTile(c, id, dc, r, focus);
    } else if (id >= IdSwatch && id < IdSwatch + kSwatchCount) {
        Box(dc, r, kBg, focus ? kAccent : Mix(Mix(kEdge, kMuted, a.hover), kText, a.select),
            focus || a.select > .5f ? Px(2) : 1, Px(8));
        const int inset = Px(7) - (int)(Px(2) * Maxf(a.hover, a.select) + .5f);
        InflateRect(&r, -inset, -inset);
        Fill(dc, r, kSwatches[id - IdSwatch].color);
    } else if (id == IdDot || id == IdVisible || id == IdAnimate) {
        const int s = Px(18);
        RECT b{r.left + Px(2), (r.top + r.bottom - s) / 2, 0, 0};
        b.right = b.left + s;
        b.bottom = b.top + s;
        const COLORREF edge = Mix(Mix(kEdge, kAccent, a.select), kText, a.hover * .7f);
        Box(dc, b, on ? Mix(kPanel, kAccent, a.select) : kPanel, focus ? kText : on ? edge : kEdge, focus ? Px(2) : 1, Px(5));
        if (a.select > .05f) {
            HPEN pen = CreatePen(PS_SOLID, Px(2), on ? Mix(kPanel, RGB(255, 255, 255), a.select) : kMuted);
            HGDIOBJ op = SelectObject(dc, pen);
            const POINT p[] = {{b.left + s * 5 / 18, b.top + s * 9 / 18},
                               {b.left + s * 8 / 18, b.top + s * 12 / 18},
                               {b.left + s * 13 / 18, b.top + s * 6 / 18}};
            Polyline(dc, p, 3);
            SelectObject(dc, op);
            DeleteObject(pen);
        }
        r.left = b.right + Px(8);
        if (!on) SetTextColor(dc, kDisabled);
        DrawTextW(dc, text, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    } else {
        Box(dc, r, down ? kBurgundy : Mix(kPanel, kGlow, a.hover * .45f),
            focus ? kAccent : Mix(Mix(kEdge, kAccent, a.hover * .8f), kText, a.select),
            focus || a.select > .5f ? Px(2) : 1, Px(8));
        DrawTextW(dc, text, -1, &r, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
    }
}

void DrawLabel(HWND c, int id, HDC dc, RECT r) {
    if (id == IdAboutLogo) {
        if (gLogo) DrawIconEx(dc, 0, 0, gLogo, r.right, r.bottom, 0, nullptr, DI_NORMAL);
        return;
    }
    wchar_t text[160];
    GetWindowTextW(c, text, ARRAYSIZE(text));
    if (id >= IdAboutName) {
        if (id == IdAboutName) SelectObject(dc, gTitle);
        else if (id == IdAboutBy) SelectObject(dc, gBold);
        else SetTextColor(dc, kMuted);
        DrawTextW(dc, text, -1, &r, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
        return;
    }
    const int slider = id >= IdSizeName ? id - IdSizeName : id - IdSizeVal;
    if (id == IdHint) SetTextColor(dc, gSaveFailed ? RGB(255, 170, 60) : kMuted);
    else if (!IsWindowEnabled(GetDlgItem(gSettings, IdSize + slider))) SetTextColor(dc, kDisabled);
    DrawTextW(dc, text, -1, &r, DT_SINGLELINE | DT_NOPREFIX | ((GetWindowLongW(c, GWL_STYLE) & SS_RIGHT) ? DT_RIGHT : 0));
}

enum Kind { KindButton, KindSlider, KindLabel };

LRESULT CALLBACK ControlProc(HWND c, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR kind) {
    switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            const int id = GetDlgCtrlID(c);
            Paint p(c);
            if (kind == KindButton) DrawButton(c, id, p.dc, p.r);
            else if (kind == KindSlider) DrawSlider(c, id, p.dc);
            else DrawLabel(c, id, p.dc, p.r);
            return 0;
        }
        case WM_MOUSEMOVE: OnMouse(c, lp); break;
        case WM_MOUSELEAVE: OnMouseLeave(c); break;
        case WM_SETTEXT: {  // Store the text without the control drawing it itself.
            const LRESULT r = DefWindowProcW(c, msg, wp, lp);
            InvalidateRect(c, nullptr, FALSE);
            return r;
        }
        case BM_SETSTATE: case BM_SETCHECK: case TBM_SETPOS: case WM_ENABLE:
        case WM_SETFOCUS: case WM_KILLFOCUS: {
            const LRESULT r = DefSubclassProc(c, msg, wp, lp);
            InvalidateRect(c, nullptr, FALSE);
            return r;
        }
        case WM_NCDESTROY: RemoveWindowSubclass(c, ControlProc, 1); break;
    }
    return DefSubclassProc(c, msg, wp, lp);
}

LRESULT CALLBACK PreviewProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        Paint p(w);
        // Dark, mid and light panels show how the colour holds up on different backgrounds.
        const COLORREF panels[] = {RGB(20, 22, 28), RGB(96, 112, 92), RGB(222, 226, 232)};
        for (int i = 0; i < 3; ++i) {
            const RECT b{p.r.right * i / 3, 0, p.r.right * (i + 1) / 3, p.r.bottom};
            Fill(p.dc, b, panels[i]);
            DrawMarker(p.dc, b, gS, GetDpiForWindow(w));
        }
        return 0;
    }
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_MOUSEMOVE) OnMouse(w, lp);
    if (msg == WM_MOUSELEAVE) OnMouseLeave(w);
    return DefWindowProcW(w, msg, wp, lp);
}

void PaintWindow(HWND w) {
    Paint p(w);
    const RECT bar{0, 0, Px(4), Px(48)};
    Fill(p.dc, bar, kAccent);
    if (gHeaderIcon) DrawIconEx(p.dc, Px(14), Px(8), gHeaderIcon, Px(32), Px(32), 0, nullptr, DI_NORMAL);
    SelectObject(p.dc, gTitle);
    RECT t{Px(56), 0, Px(300), Px(48)};
    DrawTextW(p.dc, L"SB | Crosshair", -1, &t, DT_SINGLELINE | DT_VCENTER);
    SelectObject(p.dc, gBold);
    RECT v{Px(260), 0, Px(424), Px(48)};
    SetTextColor(p.dc, RGB(214, 190, 190));
    wchar_t ver[32];
    swprintf(ver, ARRAYSIZE(ver), L"SB Studios  v%ls", kVersion);
    DrawTextW(p.dc, ver, -1, &v, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
}

// ---- controls ------------------------------------------------------------------------------------

void SyncControls() {
    if (!gSettings) return;
    const int vals[] = {gS.size, gS.thickness, gS.gap, gS.opacity};
    const bool used[] = {UsesSize(gS.style), true, UsesGap(gS.style), true};
    for (int i = 0; i < 4; ++i) {
        wchar_t t[24];
        swprintf(t, ARRAYSIZE(t), L"%d%ls", vals[i], i == 3 ? L"%" : L" px");
        EnableWindow(GetDlgItem(gSettings, IdSize + i), used[i]);
        SetDlgItemTextW(gSettings, IdSizeVal + i, t);
        InvalidateRect(GetDlgItem(gSettings, IdSizeName + i), nullptr, FALSE);
        SendDlgItemMessageW(gSettings, IdSize + i, TBM_SETPOS, TRUE, vals[i]);
    }
    CheckRadioButton(gSettings, IdStyle, IdStyle + StyleCount - 1, IdStyle + gS.style);
    CheckDlgButton(gSettings, IdDot, gS.dot ? BST_CHECKED : BST_UNCHECKED);
    EnableWindow(GetDlgItem(gSettings, IdDot), gS.style != Dot);
    CheckDlgButton(gSettings, IdVisible, gS.visible ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(gSettings, IdAnimate, gS.animations ? BST_CHECKED : BST_UNCHECKED);
    const Display d = TargetDisplay();
    const RECT& r = d.info.rcMonitor;
    const wchar_t* name = d.info.szDevice;
    if (d.info.dwFlags & MONITORINFOF_PRIMARY) name = L"Primary";
    else if (!wcsncmp(name, L"\\\\.\\", 4)) name += 4;
    wchar_t t[96];
    swprintf(t, ARRAYSIZE(t), L"Display: %ls (%ld x %ld)", name, r.right - r.left, r.bottom - r.top);
    SetDlgItemTextW(gSettings, IdDisplay, t);
    InvalidateRect(GetDlgItem(gSettings, IdPreview), nullptr, FALSE);
    for (int i = 0; i < StyleCount; ++i) InvalidateRect(GetDlgItem(gSettings, IdStyle + i), nullptr, FALSE);
    StartAnimation();
}

void Changed() {
    Sanitise(gS);
    UpdateOverlay();
    SyncControls();
    SaveSoon();
}

HICON LoadAppIcon(int size) {
    HICON icon = nullptr;
    LoadIconWithScaleDown(gInst, MAKEINTRESOURCEW(1), size, size, &icon);
    return icon;
}

void MakeDpiResources(HWND w) {
    const UINT dpi = GetDpiForWindow(w);
    for (HFONT f : {gFont, gBold, gTitle}) if (f) DeleteObject(f);
    auto make = [&](int pt, int weight) {
        return CreateFontW(-MulDiv(pt, (int)dpi, 72), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                           CLEARTYPE_QUALITY, 0, L"Segoe UI");
    };
    gFont = make(9, FW_NORMAL);
    gBold = make(9, FW_SEMIBOLD);
    gTitle = make(15, FW_BOLD);
    MakeSurfaces();

    const HICON old[] = {gHeaderIcon, gBigIcon, gSmallIcon, gLogo};
    gHeaderIcon = LoadAppIcon(Px(32));
    gLogo = LoadAppIcon(Px(128));
    gBigIcon = LoadAppIcon(GetSystemMetricsForDpi(SM_CXICON, dpi));
    gSmallIcon = LoadAppIcon(GetSystemMetricsForDpi(SM_CXSMICON, dpi));
    SendMessageW(w, WM_SETICON, ICON_BIG, (LPARAM)gBigIcon);
    SendMessageW(w, WM_SETICON, ICON_SMALL, (LPARAM)gSmallIcon);
    for (HICON i : old) if (i) DestroyIcon(i);
}

// Creates controls on first use; afterwards only repositions them (DPI change).
void Layout(HWND w) {
    MakeDpiResources(w);
    auto put = [&](int id, const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int cx, int cy) {
        HWND c = GetDlgItem(w, id);
        if (!c) {
            c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, w,
                                (HMENU)(INT_PTR)id, gInst, nullptr);
            if (id != IdPreview)
                SetWindowSubclass(c, ControlProc, 1, !lstrcmpiW(cls, WC_BUTTONW) ? KindButton
                                                         : !lstrcmpiW(cls, WC_STATICW) ? KindLabel : KindSlider);
        }
        SetWindowPos(c, nullptr, Px(x), Px(y), Px(cx), Px(cy), SWP_NOZORDER | SWP_NOACTIVATE);
        SendMessageW(c, WM_SETFONT, (WPARAM)gFont, TRUE);
        return c;
    };
    put(IdPreview, kPreviewClass, L"Live preview", 0, 16, 60, 408, 136);
    for (int i = 0; i < StyleCount; ++i)
        put(IdStyle + i, WC_BUTTONW, kStyleNames[i], BS_AUTORADIOBUTTON | (i ? 0 : WS_GROUP | WS_TABSTOP),
            16 + i * 83, 206, 76, 66);
    for (int i = 0; i < kSwatchCount; ++i)
        put(IdSwatch + i, WC_BUTTONW, kSwatches[i].name, WS_TABSTOP | (i ? 0 : WS_GROUP), 16 + i * 42, 284, 34, 30);
    put(IdCustom, WC_BUTTONW, L"Custom colour...", WS_TABSTOP, 312, 284, 112, 30);

    const wchar_t* names[] = {L"Size", L"Thickness", L"Centre gap", L"Opacity"};
    const Range ranges[] = {kSize, kThickness, kGap, kOpacity};
    for (int i = 0; i < 4; ++i) {
        const int y = 326 + i * 32;
        put(IdSizeName + i, WC_STATICW, names[i], 0, 16, y + 4, 80, 20);
        HWND t = put(IdSize + i, TRACKBAR_CLASSW, names[i], WS_TABSTOP | TBS_HORZ | TBS_NOTICKS, 96, y, 260, 28);
        SendMessageW(t, TBM_SETRANGE, FALSE, MAKELPARAM(ranges[i].lo, ranges[i].hi));
        SendMessageW(t, TBM_SETPAGESIZE, 0, i == 1 ? 1 : 5);
        put(IdSizeVal + i, WC_STATICW, L"", SS_RIGHT, 360, y + 4, 64, 20);
    }
    put(IdDot, WC_BUTTONW, L"Centre dot", WS_TABSTOP | BS_AUTOCHECKBOX, 16, 460, 130, 28);
    put(IdVisible, WC_BUTTONW, L"Show marker", WS_TABSTOP | BS_AUTOCHECKBOX, 155, 460, 130, 28);
    put(IdAnimate, WC_BUTTONW, L"UI animations", WS_TABSTOP | BS_AUTOCHECKBOX, 294, 460, 130, 28);
    put(IdDisplay, WC_BUTTONW, L"", WS_TABSTOP, 16, 498, 408, 32);
    put(IdReset, WC_BUTTONW, L"Reset defaults", WS_TABSTOP, 16, 540, 130, 32);
    put(IdAbout, WC_BUTTONW, L"About", WS_TABSTOP, 155, 540, 130, 32);
    put(IdQuit, WC_BUTTONW, L"Quit", WS_TABSTOP, 294, 540, 130, 32);
    put(IdHint, WC_STATICW, L"", 0, 16, 582, 408, 20);

    put(IdAboutLogo, WC_STATICW, L"SB Crosshair logo", 0, 156, 76, 128, 128);
    wchar_t name[48];
    swprintf(name, ARRAYSIZE(name), L"SB | Crosshair %ls", kVersion);
    put(IdAboutName, WC_STATICW, name, 0, 16, 220, 408, 32);
    put(IdAboutBy, WC_STATICW, L"Created by xSablex for SB Studios", 0, 16, 256, 408, 20);
    put(IdAboutText, WC_STATICW, L"Free and open source under the MIT licence.\nThe SB name and logo are reserved.",
        0, 16, 284, 408, 40);
    put(IdUpdates, WC_BUTTONW, L"Check for updates", WS_TABSTOP, 86, 344, 268, 32);
    put(IdGitHub, WC_BUTTONW, L"GitHub", WS_TABSTOP, 86, 386, 129, 32);
    put(IdReleases, WC_BUTTONW, L"Releases", WS_TABSTOP, 225, 386, 129, 32);
    put(IdAboutUrl, WC_STATICW, L"These open github.com/xSablex/sb-crosshair in your browser.", 0, 16, 430, 408, 20);
    put(IdBack, WC_BUTTONW, L"Back", WS_TABSTOP, 16, 540, 408, 32);
}

// Switches between the settings and About pages, which share one window.
void ShowPage(bool about) {
    gAboutPage = about;
    gHot = 0;
    for (int id = IdPreview; id < IdLast; ++id)
        if (HWND c = GetDlgItem(gSettings, id)) ShowWindow(c, (id >= IdAboutLogo) == about ? SW_SHOWNA : SW_HIDE);
    if (GetForegroundWindow() == gSettings) SetFocus(GetDlgItem(gSettings, about ? IdUpdates : IdAbout));
}

// Opens a page in the default browser. Only ever called from a button; the program itself has no network code.
void OpenLink(const wchar_t* url) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const bool ok = (INT_PTR)ShellExecuteW(gSettings, L"open", url, nullptr, nullptr, SW_SHOWNORMAL) > 32;
    if (SUCCEEDED(com)) CoUninitialize();
    if (!ok) SetDlgItemTextW(gSettings, IdAboutUrl, L"Couldn't open a browser. Go to github.com/xSablex/sb-crosshair");
}

void PickCustomColor(HWND owner) {
    static COLORREF custom[16];
    CHOOSECOLORW cc{};
    cc.lStructSize = sizeof cc;
    cc.hwndOwner = owner;
    cc.rgbResult = gS.color;
    cc.lpCustColors = custom;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&cc)) { gS.color = cc.rgbResult; Changed(); }
}

void OnCommand(HWND w, int id, int code) {
    if (id == IDCANCEL) {  // Esc
        if (gAboutPage) ShowPage(false);
        else SendMessageW(w, WM_CLOSE, 0, 0);
        return;
    }
    if (code != BN_CLICKED) return;
    if (id >= IdSwatch && id < IdSwatch + kSwatchCount) {
        gS.color = kSwatches[id - IdSwatch].color;
        Changed();
        return;
    }
    if (id >= IdStyle && id < IdStyle + StyleCount) {
        gS.style = id - IdStyle;
        Changed();
        return;
    }
    switch (id) {
        case IdCustom: PickCustomColor(w); break;
        case IdDot: gS.dot = IsDlgButtonChecked(w, IdDot) == BST_CHECKED; Changed(); break;
        case IdVisible: gS.visible = IsDlgButtonChecked(w, IdVisible) == BST_CHECKED; Changed(); break;
        case IdAnimate: gS.animations = IsDlgButtonChecked(w, IdAnimate) == BST_CHECKED; Changed(); break;
        case IdAbout: ShowPage(true); break;
        case IdBack: ShowPage(false); break;
        case IdUpdates: case IdReleases: OpenLink(kReleasesUrl); break;
        case IdGitHub: OpenLink(kRepoUrl); break;
        case IdDisplay: NextDisplay(); Changed(); break;
        case IdReset: {  // Appearance and display return to defaults; show/hide and animations stay as they are.
            const bool visible = gS.visible, animations = gS.animations;
            gS = Settings{};
            gS.visible = visible;
            gS.animations = animations;
            Changed();
            break;
        }
        case IdQuit: DestroyWindow(gOverlay); break;
    }
}

LRESULT CALLBACK SettingsProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            gSettings = w;
            gHot = 0;
            gMouseIn = gTicking = false;
            gGlowA = 0;
            const BOOL dark = TRUE;
            DwmSetWindowAttribute(w, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
            Layout(w);
            ShowPage(false);
            SetHint();
            SyncControls();  // The window isn't visible yet, so this settles without animating.
            return 0;
        }
        case WM_DPICHANGED: {
            const RECT* r = (const RECT*)lp;
            SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            Layout(w);
            RedrawWindow(w, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: PaintWindow(w); return 0;
        case WM_MOUSEMOVE: OnMouse(w, lp); return 0;
        case WM_MOUSELEAVE: OnMouseLeave(w); return 0;
        case WM_TIMER:
            if (wp == kAnimTimer) {
                if (IsIconic(w) || !IsWindowVisible(w)) StopAnimation();
                else StepAnimation(false);
            }
            return 0;
        case WM_SIZE:
            if (wp == SIZE_MINIMIZED) StopAnimation();
            break;
        case WM_SHOWWINDOW:
            if (!wp) StopAnimation();
            break;
        case WM_HSCROLL: {
            if (!lp) break;
            const int v = (int)SendMessageW((HWND)lp, TBM_GETPOS, 0, 0);
            int* const fields[] = {&gS.size, &gS.thickness, &gS.gap, &gS.opacity};
            const int i = GetDlgCtrlID((HWND)lp) - IdSize;
            if (i >= 0 && i < 4 && *fields[i] != v) { *fields[i] = v; Changed(); }
            return 0;
        }
        case WM_COMMAND: OnCommand(w, LOWORD(wp), HIWORD(wp)); return 0;
        case WM_CLOSE: DestroyWindow(w); return 0;
        case WM_DESTROY: {
            StopAnimation();
            if (!IsIconic(w)) {
                RECT r;
                GetWindowRect(w, &r);
                gWinX = r.left;
                gWinY = r.top;
            }
            gSettings = nullptr;
            SaveNow();
            // Only the small overlay is left running, so give the settings window's memory back to Windows.
            for (Surface* s : {&gGlow, &gBack, &gScratch}) s->Free();
            PostMessageW(gOverlay, kMsgTrim, 0, 0);
            return 0;
        }
    }
    return DefWindowProcW(w, msg, wp, lp);
}

void OpenSettings(int show) {
    if (gSettings) {
        if (IsIconic(gSettings)) ShowWindow(gSettings, SW_RESTORE);
        SetForegroundWindow(GetLastActivePopup(gSettings));
        return;
    }
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    // Saved position if it is still on a display, otherwise the middle of the primary work area.
    const bool havePos = gWinX != CW_USEDEFAULT && gWinY != CW_USEDEFAULT;
    HMONITOR mon = havePos ? MonitorFromPoint({gWinX + 60, gWinY + 20}, MONITOR_DEFAULTTONULL) : nullptr;
    const bool saved = mon != nullptr;
    if (!mon) mon = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    UINT dpi = 96, dy = 96;
    GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &dpi, &dy);
    RECT r{0, 0, ScalePx(kClientW, dpi), ScalePx(kClientH, dpi)};
    AdjustWindowRectExForDpi(&r, style, FALSE, 0, dpi);
    const int cx = r.right - r.left, cy = r.bottom - r.top;
    MONITORINFO mi{};
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(mon, &mi);
    const RECT& a = mi.rcWork;
    const int x = saved ? gWinX : a.left + (a.right - a.left - cx) / 2;
    const int y = saved ? gWinY : Max(a.top, a.top + (a.bottom - a.top - cy) / 2);
    HWND w = CreateWindowExW(0, kSettingsClass, L"SB | Crosshair", style, x, y, cx, cy, nullptr, nullptr, gInst, nullptr);
    if (w) ShowWindow(w, show);
}
