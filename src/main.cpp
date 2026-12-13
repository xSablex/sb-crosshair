// SB | Crosshair v1.0.0 - SB Studios / xSABLEX
// Static visual-reference overlay. Uses only documented Win32 window APIs: no hooks, no injection,
// no access to other processes, no network, no registry writes, no elevation, no polling.
#include "marker.h"
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <initializer_list>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

namespace {

constexpr wchar_t kOverlayClass[] = L"SBCrosshairOverlay";
constexpr wchar_t kSettingsClass[] = L"SBCrosshairSettings";
constexpr wchar_t kPreviewClass[] = L"SBCrosshairPreview";
constexpr UINT kMsgTray = WM_APP + 1, kMsgOpen = WM_APP + 2;
constexpr UINT_PTR kSaveTimer = 1;

constexpr COLORREF kBg = RGB(17, 18, 23), kPanel = RGB(30, 32, 40), kEdge = RGB(58, 62, 76),
                   kText = RGB(236, 238, 244), kMuted = RGB(156, 162, 178), kAccent = RGB(255, 45, 70),
                   kBurgundy = RGB(0x38, 0x0E, 0x0E);  // SB brand colour

enum Id {
    IdPreview = 100, IdSwatch = 110, IdCustom = 130,
    IdSize = 140, IdThickness, IdGap, IdOpacity,      // sliders
    IdSizeVal = 150,                                  // value labels, same order
    IdDot = 160, IdVisible, IdDisplay, IdReset, IdQuit, IdHint,
    IdSizeName = 170,                                 // slider names, same order
    IdTrayOpen = 200, IdTrayToggle, IdTrayQuit
};

struct Swatch { const wchar_t* name; COLORREF color; };
constexpr Swatch kSwatches[] = {
    {L"SB red", RGB(255, 45, 70)}, {L"Green", RGB(0, 255, 102)}, {L"Cyan", RGB(0, 229, 255)},
    {L"Yellow", RGB(255, 230, 0)}, {L"Magenta", RGB(255, 64, 255)}, {L"White", RGB(255, 255, 255)},
    {L"Black", RGB(0, 0, 0)}};
constexpr int kSwatchCount = ARRAYSIZE(kSwatches);

HINSTANCE gInst;
HWND gOverlay, gSettings;
HFONT gFont, gBold, gTitle;
HBRUSH gBgBrush;
HICON gIcon;
UINT gTaskbarCreated;
Settings gS;
int gWinX = CW_USEDEFAULT, gWinY = CW_USEDEFAULT;
wchar_t gIni[MAX_PATH];
bool gSaveFailed;

// ---- persistence: a plain text INI next to the executable --------------------------------------

int IniInt(const wchar_t* key, int def) {
    return (int)GetPrivateProfileIntW(L"Crosshair", key, def, gIni);
}

void Load() {
    const DWORD n = GetModuleFileNameW(nullptr, gIni, MAX_PATH);
    wchar_t* dot = n && n < MAX_PATH ? wcsrchr(gIni, L'.') : nullptr;
    if (!dot || dot - gIni > MAX_PATH - 10) { gIni[0] = 0; return; }
    wcscpy(dot, L".ini");
    const Settings d;
    gS.color = (COLORREF)IniInt(L"Color", (int)d.color);
    gS.size = IniInt(L"Size", d.size);
    gS.thickness = IniInt(L"Thickness", d.thickness);
    gS.gap = IniInt(L"Gap", d.gap);
    gS.opacity = IniInt(L"Opacity", d.opacity);
    gS.dot = IniInt(L"CentreDot", d.dot) != 0;
    gS.visible = IniInt(L"Visible", d.visible) != 0;
    GetPrivateProfileStringW(L"Crosshair", L"Display", L"", gS.display, ARRAYSIZE(gS.display), gIni);
    gWinX = IniInt(L"WindowX", CW_USEDEFAULT);
    gWinY = IniInt(L"WindowY", CW_USEDEFAULT);
    Sanitise(gS);
}

bool Save() {
    char buf[512];
    const int n = snprintf(buf, sizeof buf,
        "[Crosshair]\r\nColor=%lu\r\nSize=%d\r\nThickness=%d\r\nGap=%d\r\nOpacity=%d\r\n"
        "CentreDot=%d\r\nVisible=%d\r\nDisplay=%ls\r\nWindowX=%d\r\nWindowY=%d\r\n",
        (unsigned long)gS.color, gS.size, gS.thickness, gS.gap, gS.opacity, gS.dot, gS.visible,
        gS.display, gWinX, gWinY);
    if (!gIni[0] || n <= 0 || n >= (int)sizeof buf) return false;
    // Write a temporary file, then swap it in, so a crash can't leave a half-written file.
    wchar_t tmp[MAX_PATH + 4];
    wcscpy(tmp, gIni);
    wcscat(tmp, L".t");
    HANDLE f = CreateFileW(tmp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD wrote = 0;
    const bool ok = WriteFile(f, buf, (DWORD)n, &wrote, nullptr) && wrote == (DWORD)n;
    CloseHandle(f);
    if (ok && MoveFileExW(tmp, gIni, MOVEFILE_REPLACE_EXISTING)) return true;
    DeleteFileW(tmp);
    return false;
}

void SetHint() {
    if (gSettings)
        SetDlgItemTextW(gSettings, IdHint, gSaveFailed
            ? L"Settings could not be saved: this folder is not writable."
            : L"Closing this window keeps the marker running. Reopen it from the tray.");
}

void SaveNow() {
    KillTimer(gOverlay, kSaveTimer);
    const bool failed = !Save();
    if (failed != gSaveFailed) { gSaveFailed = failed; SetHint(); }
}

// One-shot timer so that dragging a slider writes the file once, after it settles.
void SaveSoon() { SetTimer(gOverlay, kSaveTimer, 400, nullptr); }

// ---- displays ----------------------------------------------------------------------------------

struct Display { MONITORINFOEXW info; HMONITOR handle; };
struct DisplayList { Display items[16]; int count; };

BOOL CALLBACK AddDisplay(HMONITOR m, HDC, LPRECT, LPARAM p) {
    auto* list = (DisplayList*)p;
    if (list->count == (int)ARRAYSIZE(list->items)) return FALSE;
    Display& d = list->items[list->count];
    d.info.cbSize = sizeof d.info;
    d.handle = m;
    if (GetMonitorInfoW(m, &d.info)) ++list->count;
    return TRUE;
}

// The chosen display, or the Windows primary when none is chosen or it is disconnected.
Display TargetDisplay() {
    DisplayList list{};
    EnumDisplayMonitors(nullptr, nullptr, AddDisplay, (LPARAM)&list);
    const Display* primary = nullptr;
    for (int i = 0; i < list.count; ++i) {
        const Display& d = list.items[i];
        if (gS.display[0] && !lstrcmpiW(d.info.szDevice, gS.display)) return d;
        if (d.info.dwFlags & MONITORINFOF_PRIMARY) primary = &d;
    }
    if (primary) return *primary;
    Display none{};
    none.info.rcMonitor = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    return none;
}

void NextDisplay() {
    DisplayList list{};
    EnumDisplayMonitors(nullptr, nullptr, AddDisplay, (LPARAM)&list);
    // Order: primary (stored as empty), then each secondary display.
    bool take = !gS.display[0];
    for (int i = 0; i < list.count; ++i) {
        const auto& info = list.items[i].info;
        if (info.dwFlags & MONITORINFOF_PRIMARY) continue;
        if (take) { wcscpy(gS.display, info.szDevice); return; }
        take = !lstrcmpiW(info.szDevice, gS.display);
    }
    gS.display[0] = 0;
}

// ---- overlay -----------------------------------------------------------------------------------

// Renders the marker into a 32-bit DIB selected into a memory DC.
struct MarkerBitmap {
    HDC dc = nullptr;
    HBITMAP bmp = nullptr;
    HGDIOBJ old = nullptr;
    Geometry g{};
    explicit MarkerBitmap(UINT dpi) {
        g = Measure(gS, dpi);
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = g.extent;
        bi.bmiHeader.biHeight = -g.extent;  // top-down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        void* bits = nullptr;
        dc = CreateCompatibleDC(nullptr);
        bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!dc || !bmp) return;
        old = SelectObject(dc, bmp);
        Rasterise(gS, g, (DWORD*)bits);
    }
    ~MarkerBitmap() {
        if (old) SelectObject(dc, old);
        if (bmp) DeleteObject(bmp);
        if (dc) DeleteDC(dc);
    }
    MarkerBitmap(const MarkerBitmap&) = delete;
    MarkerBitmap& operator=(const MarkerBitmap&) = delete;
    bool ok() const { return old != nullptr; }
};

// Redraws and re-centres the overlay. Called only when a setting or the display layout changes.
void UpdateOverlay() {
    const Display d = TargetDisplay();
    UINT dx = 96, dy = 96;
    if (d.handle) GetDpiForMonitor(d.handle, MDT_EFFECTIVE_DPI, &dx, &dy);
    MarkerBitmap m(dx);
    if (m.ok()) {
        POINT pos = CentreOn(d.info.rcMonitor, m.g.extent), src{0, 0};
        SIZE size{m.g.extent, m.g.extent};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(gOverlay, nullptr, &pos, &size, m.dc, &src, 0, &blend, ULW_ALPHA);
    }
    if (gS.visible)
        SetWindowPos(gOverlay, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
    else
        ShowWindow(gOverlay, SW_HIDE);
}

// ---- tray --------------------------------------------------------------------------------------

void Tray(DWORD action) {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof n;
    n.hWnd = gOverlay;
    n.uID = 1;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    n.uCallbackMessage = kMsgTray;
    n.hIcon = gIcon;
    wcscpy(n.szTip, L"SB | Crosshair");
    Shell_NotifyIconW(action, &n);
}

HICON MakeIcon() {
    constexpr int N = 32;
    static DWORD px[N * N];
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            const int dx = abs(2 * x - 31), dy = abs(2 * y - 31);
            const bool arm = (dx <= 3 && dy >= 9 && dy <= 25) || (dy <= 3 && dx >= 9 && dx <= 25);
            px[y * N + x] = arm || (dx <= 3 && dy <= 3) ? 0xFFFF2D46 : 0xFF111217;
        }
    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmMask = CreateBitmap(N, N, 1, 1, nullptr);
    ii.hbmColor = CreateBitmap(N, N, 1, 32, px);
    HICON icon = CreateIconIndirect(&ii);
    DeleteObject(ii.hbmMask);
    DeleteObject(ii.hbmColor);
    return icon;
}

// ---- settings window ---------------------------------------------------------------------------

int Px(int v) { return ScalePx(v, GetDpiForWindow(gSettings)); }

void SyncControls() {
    if (!gSettings) return;
    const int vals[] = {gS.size, gS.thickness, gS.gap, gS.opacity};
    for (int i = 0; i < 4; ++i) {
        wchar_t t[24];
        if (i == 0 && vals[0] == 0) wcscpy(t, L"Dot only");
        else swprintf(t, ARRAYSIZE(t), L"%d%ls", vals[i], i == 3 ? L"%" : L" px");
        SetDlgItemTextW(gSettings, IdSizeVal + i, t);
        SendDlgItemMessageW(gSettings, IdSize + i, TBM_SETPOS, TRUE, vals[i]);
    }
    CheckDlgButton(gSettings, IdDot, gS.dot ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(gSettings, IdVisible, gS.visible ? BST_CHECKED : BST_UNCHECKED);
    const Display d = TargetDisplay();
    const RECT& r = d.info.rcMonitor;
    const wchar_t* name = d.info.szDevice;
    if (d.info.dwFlags & MONITORINFOF_PRIMARY) name = L"Primary";
    else if (!wcsncmp(name, L"\\\\.\\", 4)) name += 4;
    wchar_t t[96];
    swprintf(t, ARRAYSIZE(t), L"Display: %ls (%ld x %ld)", name, r.right - r.left, r.bottom - r.top);
    SetDlgItemTextW(gSettings, IdDisplay, t);
    InvalidateRect(GetDlgItem(gSettings, IdPreview), nullptr, FALSE);
    for (int i = 0; i < kSwatchCount; ++i) InvalidateRect(GetDlgItem(gSettings, IdSwatch + i), nullptr, TRUE);
    InvalidateRect(GetDlgItem(gSettings, IdCustom), nullptr, TRUE);
}

void Changed() {
    Sanitise(gS);
    UpdateOverlay();
    SyncControls();
    SaveSoon();
}

void MakeFonts(UINT dpi) {
    for (HFONT f : {gFont, gBold, gTitle}) if (f) DeleteObject(f);
    auto make = [&](int pt, int weight) {
        return CreateFontW(-MulDiv(pt, (int)dpi, 72), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                           CLEARTYPE_QUALITY, 0, L"Segoe UI");
    };
    gFont = make(9, FW_NORMAL);
    gBold = make(9, FW_SEMIBOLD);
    gTitle = make(15, FW_BOLD);
}

// Creates controls on first use; afterwards only repositions them (DPI change).
void Layout(HWND w) {
    MakeFonts(GetDpiForWindow(w));
    auto put = [&](int id, const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int cx, int cy) {
        HWND c = GetDlgItem(w, id);
        if (!c) c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, w,
                                    (HMENU)(INT_PTR)id, gInst, nullptr);
        SetWindowPos(c, nullptr, Px(x), Px(y), Px(cx), Px(cy), SWP_NOZORDER | SWP_NOACTIVATE);
        SendMessageW(c, WM_SETFONT, (WPARAM)gFont, TRUE);
        return c;
    };
    put(IdPreview, kPreviewClass, L"Live preview", 0, 16, 60, 408, 150);
    for (int i = 0; i < kSwatchCount; ++i)
        put(IdSwatch + i, WC_BUTTONW, kSwatches[i].name, WS_TABSTOP, 16 + i * 42, 222, 34, 30);
    put(IdCustom, WC_BUTTONW, L"Custom colour...", WS_TABSTOP, 312, 222, 112, 30);

    const wchar_t* names[] = {L"Size", L"Thickness", L"Centre gap", L"Opacity"};
    const Range ranges[] = {kSize, kThickness, kGap, kOpacity};
    for (int i = 0; i < 4; ++i) {
        const int y = 268 + i * 34;
        put(IdSizeName + i, WC_STATICW, names[i], 0, 16, y + 4, 80, 20);
        HWND t = put(IdSize + i, TRACKBAR_CLASSW, names[i], WS_TABSTOP | TBS_HORZ | TBS_NOTICKS, 96, y, 260, 28);
        SendMessageW(t, TBM_SETRANGE, FALSE, MAKELPARAM(ranges[i].lo, ranges[i].hi));
        SendMessageW(t, TBM_SETPAGESIZE, 0, i == 1 ? 1 : 5);
        put(IdSizeVal + i, WC_STATICW, L"", SS_RIGHT, 360, y + 4, 64, 20);
    }
    put(IdDot, WC_BUTTONW, L"Centre dot", WS_TABSTOP | BS_AUTOCHECKBOX, 16, 412, 190, 28);
    put(IdVisible, WC_BUTTONW, L"Show marker", WS_TABSTOP | BS_AUTOCHECKBOX, 224, 412, 200, 28);
    put(IdDisplay, WC_BUTTONW, L"", WS_TABSTOP, 16, 450, 408, 32);
    put(IdReset, WC_BUTTONW, L"Reset defaults", WS_TABSTOP, 16, 490, 200, 32);
    put(IdQuit, WC_BUTTONW, L"Quit", WS_TABSTOP, 224, 490, 200, 32);
    put(IdHint, WC_STATICW, L"", 0, 16, 532, 408, 20);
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

bool IsPresetColor() {
    for (const auto& s : kSwatches) if (s.color == gS.color) return true;
    return false;
}

LRESULT DrawButton(const NMCUSTOMDRAW* cd) {
    if (cd->dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT;
    const int id = (int)cd->hdr.idFrom;
    HDC dc = cd->hdc;
    RECT r = cd->rc;
    const bool focus = cd->uItemState & CDIS_FOCUS, hot = cd->uItemState & CDIS_HOT,
               down = cd->uItemState & CDIS_SELECTED;
    Fill(dc, r, kBg);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, kText);
    wchar_t text[96];
    GetWindowTextW(cd->hdr.hwndFrom, text, ARRAYSIZE(text));
    if (id >= IdSwatch && id < IdSwatch + kSwatchCount) {
        const COLORREF c = kSwatches[id - IdSwatch].color;
        const bool sel = c == gS.color;
        Box(dc, r, kBg, sel ? kText : focus ? kAccent : kEdge, sel || focus ? Px(2) : 1, Px(8));
        InflateRect(&r, -Px(6), -Px(6));
        Fill(dc, r, c);
        if (focus) {
            RECT f = cd->rc;
            InflateRect(&f, -Px(4), -Px(4));
            SetTextColor(dc, RGB(255, 255, 255));
            DrawFocusRect(dc, &f);
        }
    } else if (id == IdDot || id == IdVisible) {
        const bool on = IsDlgButtonChecked(gSettings, id) == BST_CHECKED;
        const int s = Px(18);
        RECT b{r.left + Px(2), (r.top + r.bottom - s) / 2, 0, 0};
        b.right = b.left + s;
        b.bottom = b.top + s;
        Box(dc, b, on ? kAccent : kPanel, focus || hot ? kText : on ? kAccent : kEdge, focus ? Px(2) : 1, Px(5));
        if (on) {
            HPEN pen = CreatePen(PS_SOLID, Px(2), RGB(255, 255, 255));
            HGDIOBJ op = SelectObject(dc, pen);
            const POINT p[] = {{b.left + s * 5 / 18, b.top + s * 9 / 18},
                               {b.left + s * 8 / 18, b.top + s * 12 / 18},
                               {b.left + s * 13 / 18, b.top + s * 6 / 18}};
            Polyline(dc, p, 3);
            SelectObject(dc, op);
            DeleteObject(pen);
        }
        r.left = b.right + Px(8);
        DrawTextW(dc, text, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    } else {
        const bool custom = id == IdCustom && !IsPresetColor();
        Box(dc, r, down ? kEdge : hot ? RGB(42, 45, 56) : kPanel, focus ? kAccent : custom ? kText : kEdge,
            focus || custom ? Px(2) : 1, Px(8));
        DrawTextW(dc, text, -1, &r, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
    }
    return CDRF_SKIPDEFAULT;
}

LRESULT DrawSlider(const NMCUSTOMDRAW* cd) {
    if (cd->dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
    if (cd->dwDrawStage != CDDS_ITEMPREPAINT) return CDRF_DODEFAULT;
    RECT r = cd->rc;
    if (cd->dwItemSpec == TBCD_CHANNEL) {
        const int mid = (r.top + r.bottom) / 2;
        r.top = mid - Px(2);
        r.bottom = mid + Px(2);
        Fill(cd->hdc, r, kEdge);
        RECT thumb;
        SendMessageW(cd->hdr.hwndFrom, TBM_GETTHUMBRECT, 0, (LPARAM)&thumb);
        r.right = (thumb.left + thumb.right) / 2;
        Fill(cd->hdc, r, kAccent);
    } else if (cd->dwItemSpec == TBCD_THUMB) {
        const bool focus = GetFocus() == cd->hdr.hwndFrom;
        Box(cd->hdc, r, kText, focus ? kAccent : kText, focus ? Px(2) : 1, Px(6));
    }
    return CDRF_SKIPDEFAULT;
}

void PaintPreview(HWND w) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(w, &ps);
    RECT r;
    GetClientRect(w, &r);
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, r.right, r.bottom);
    HGDIOBJ old = SelectObject(mem, bmp);
    // Dark, mid and light panels show how the colour holds up on different backgrounds.
    const COLORREF panels[] = {RGB(20, 22, 28), RGB(96, 112, 92), RGB(222, 226, 232)};
    MarkerBitmap m(GetDpiForWindow(w));
    const BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    for (int i = 0; i < 3; ++i) {
        const RECT b{r.right * i / 3, 0, r.right * (i + 1) / 3, r.bottom};
        Fill(mem, b, panels[i]);
        if (!m.ok()) continue;
        const int e = m.g.extent;
        GdiAlphaBlend(mem, (b.left + b.right - e) / 2, (b.bottom - e) / 2, e, e, m.dc, 0, 0, e, e, blend);
    }
    BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(w, &ps);
}

LRESULT CALLBACK PreviewProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) { PaintPreview(w); return 0; }
    if (msg == WM_ERASEBKGND) return 1;
    return DefWindowProcW(w, msg, wp, lp);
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
    if (id == IDCANCEL) { SendMessageW(w, WM_CLOSE, 0, 0); return; }  // Esc
    if (code != BN_CLICKED) return;
    if (id >= IdSwatch && id < IdSwatch + kSwatchCount) {
        gS.color = kSwatches[id - IdSwatch].color;
        Changed();
        return;
    }
    switch (id) {
        case IdCustom: PickCustomColor(w); break;
        case IdDot: gS.dot = IsDlgButtonChecked(w, IdDot) == BST_CHECKED; Changed(); break;
        case IdVisible: gS.visible = IsDlgButtonChecked(w, IdVisible) == BST_CHECKED; Changed(); break;
        case IdDisplay: NextDisplay(); Changed(); break;
        case IdReset: {  // Appearance and display return to defaults; show/hide stays as the user left it.
            const bool visible = gS.visible;
            gS = Settings{};
            gS.visible = visible;
            Changed();
            break;
        }
        case IdQuit: DestroyWindow(gOverlay); break;
    }
}

void PaintHeader(HWND w) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(w, &ps);
    const RECT band{0, 0, Px(440), Px(48)}, bar{0, 0, Px(4), Px(48)};
    Fill(dc, band, kBurgundy);
    Fill(dc, bar, kAccent);
    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ old = SelectObject(dc, gTitle);
    RECT t{Px(16), 0, Px(300), Px(48)};
    SetTextColor(dc, kAccent);
    DrawTextW(dc, L"SB", -1, &t, DT_SINGLELINE | DT_VCENTER);
    SIZE sz;
    GetTextExtentPoint32W(dc, L"SB", 2, &sz);
    t.left += sz.cx;
    SetTextColor(dc, kText);
    DrawTextW(dc, L" | Crosshair", -1, &t, DT_SINGLELINE | DT_VCENTER);
    SelectObject(dc, gBold);
    RECT v{Px(260), 0, Px(424), Px(48)};
    SetTextColor(dc, RGB(214, 190, 190));
    wchar_t ver[32];
    swprintf(ver, ARRAYSIZE(ver), L"SB Studios  v%ls", kVersion);
    DrawTextW(dc, ver, -1, &v, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    SelectObject(dc, old);
    EndPaint(w, &ps);
}

LRESULT CALLBACK SettingsProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            gSettings = w;
            const BOOL dark = TRUE;
            DwmSetWindowAttribute(w, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
            Layout(w);
            SetHint();
            SyncControls();
            return 0;
        }
        case WM_DPICHANGED: {
            const RECT* r = (const RECT*)lp;
            SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            Layout(w);
            InvalidateRect(w, nullptr, TRUE);
            return 0;
        }
        case WM_PAINT: PaintHeader(w); return 0;
        case WM_CTLCOLORSTATIC: {
            const int id = GetDlgCtrlID((HWND)lp);
            SetTextColor((HDC)wp, id == IdHint ? (gSaveFailed ? RGB(255, 170, 60) : kMuted) : kText);
            SetBkColor((HDC)wp, kBg);
            return (LRESULT)gBgBrush;
        }
        case WM_HSCROLL: {
            if (!lp) break;
            const int v = (int)SendMessageW((HWND)lp, TBM_GETPOS, 0, 0);
            int* const fields[] = {&gS.size, &gS.thickness, &gS.gap, &gS.opacity};
            const int i = GetDlgCtrlID((HWND)lp) - IdSize;
            if (i >= 0 && i < 4 && *fields[i] != v) { *fields[i] = v; Changed(); }
            return 0;
        }
        case WM_NOTIFY: {
            const auto* h = (const NMHDR*)lp;
            if (h->code == (UINT)NM_CUSTOMDRAW) {
                const auto* cd = (const NMCUSTOMDRAW*)lp;
                return h->idFrom >= IdSize && h->idFrom <= IdOpacity ? DrawSlider(cd) : DrawButton(cd);
            }
            break;
        }
        case WM_COMMAND: OnCommand(w, LOWORD(wp), HIWORD(wp)); return 0;
        case WM_CLOSE: DestroyWindow(w); return 0;
        case WM_DESTROY: {
            if (!IsIconic(w)) {
                RECT r;
                GetWindowRect(w, &r);
                gWinX = r.left;
                gWinY = r.top;
            }
            gSettings = nullptr;
            SaveNow();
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
    RECT r{0, 0, ScalePx(440, dpi), ScalePx(560, dpi)};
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

void TrayMenu() {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, IdTrayOpen, L"Settings");
    AppendMenuW(m, MF_STRING | (gS.visible ? MF_CHECKED : 0), IdTrayToggle, L"Show marker");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, IdTrayQuit, L"Quit");
    SetMenuDefaultItem(m, IdTrayOpen, FALSE);
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(gOverlay);  // Required by Windows so the menu closes on an outside click.
    const int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, p.x, p.y, 0, gOverlay, nullptr);
    DestroyMenu(m);
    if (id == IdTrayOpen) OpenSettings(SW_SHOWNORMAL);
    else if (id == IdTrayToggle) { gS.visible = !gS.visible; Changed(); }
    else if (id == IdTrayQuit) DestroyWindow(gOverlay);
}

LRESULT CALLBACK OverlayProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (gTaskbarCreated && msg == gTaskbarCreated) { Tray(NIM_ADD); return 0; }  // Explorer restarted
    switch (msg) {
        case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_DISPLAYCHANGE:
        case WM_DPICHANGED:
        case WM_SETTINGCHANGE:
            UpdateOverlay();
            SyncControls();
            return 0;
        case WM_TIMER:
            if (wp == kSaveTimer) SaveNow();
            return 0;
        case kMsgOpen: OpenSettings(SW_SHOWNORMAL); return 0;
        case kMsgTray:
            if (lp == WM_LBUTTONUP) OpenSettings(SW_SHOWNORMAL);
            else if (lp == WM_RBUTTONUP) TrayMenu();
            return 0;
        case WM_ENDSESSION:
            if (wp) SaveNow();
            return 0;
        case WM_DESTROY:
            if (gSettings) DestroyWindow(gSettings);
            SaveNow();
            Tray(NIM_DELETE);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

bool Register(const wchar_t* name, WNDPROC proc, HBRUSH bg) {
    WNDCLASSEXW c{};
    c.cbSize = sizeof c;
    c.lpfnWndProc = proc;
    c.hInstance = gInst;
    c.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    c.hIcon = c.hIconSm = gIcon;
    c.hbrBackground = bg;
    c.lpszClassName = name;
    return RegisterClassExW(&c) != 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    // Also declared in the manifest; this covers a build without the embedded manifest.
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    HANDLE once = CreateMutexW(nullptr, FALSE, L"Local\\SBCrosshair.SingleInstance");
    if (once && GetLastError() == ERROR_ALREADY_EXISTS) {
        // Already running: ask that copy to open its settings window.
        if (HWND other = FindWindowW(kOverlayClass, nullptr)) {
            DWORD pid = 0;
            GetWindowThreadProcessId(other, &pid);
            AllowSetForegroundWindow(pid);
            PostMessageW(other, kMsgOpen, 0, 0);
        }
        CloseHandle(once);
        return 0;
    }

    gInst = inst;
    Load();
    const INITCOMMONCONTROLSEX icc{sizeof icc, ICC_BAR_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    gIcon = MakeIcon();
    gBgBrush = CreateSolidBrush(kBg);
    gTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    if (!Register(kOverlayClass, OverlayProc, nullptr) || !Register(kSettingsClass, SettingsProc, gBgBrush) ||
        !Register(kPreviewClass, PreviewProc, nullptr))
        return 1;
    gOverlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                               kOverlayClass, L"SB | Crosshair overlay", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
    if (!gOverlay) return 1;
    UpdateOverlay();
    Tray(NIM_ADD);
    OpenSettings(show);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (gSettings && IsDialogMessageW(gSettings, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
