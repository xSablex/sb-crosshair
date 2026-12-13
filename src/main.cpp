// SB | Crosshair v1.0.0 - SB Studios / xSABLEX
// Static visual-reference overlay. Uses only documented Win32 window APIs: no injection, no input
// hooks, no access to other processes, no network, no registry writes, no elevation, no polling.
#include "marker.h"
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <initializer_list>
#include <math.h>
#include <objbase.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

namespace {

constexpr wchar_t kOverlayClass[] = L"SBCrosshairOverlay";
constexpr wchar_t kSettingsClass[] = L"SBCrosshairSettings";
constexpr wchar_t kPreviewClass[] = L"SBCrosshairPreview";
constexpr UINT kMsgTray = WM_APP + 1, kMsgOpen = WM_APP + 2, kMsgTrim = WM_APP + 3;
constexpr UINT_PTR kSaveTimer = 1, kRaiseTimer = 2, kAnimTimer = 3;

constexpr COLORREF kBg = RGB(17, 18, 23), kPanel = RGB(30, 32, 40), kEdge = RGB(58, 62, 76),
                   kText = RGB(236, 238, 244), kMuted = RGB(156, 162, 178), kAccent = RGB(255, 45, 70),
                   kDisabled = RGB(92, 96, 110), kGlow = RGB(122, 28, 34),
                   kBurgundy = RGB(0x38, 0x0E, 0x0E);  // SB brand colour

enum Id {
    IdPreview = 100, IdSwatch = 110, IdStyle = 120, IdCustom = 130,
    IdSize = 140, IdThickness, IdGap, IdOpacity,      // sliders
    IdSizeVal = 150,                                  // value labels, same order
    IdDot = 160, IdVisible, IdDisplay, IdReset, IdQuit, IdHint,
    IdSizeName = 170,                                 // slider names, same order
    IdAnimate = 174, IdAbout,
    IdAboutLogo = 180, IdAboutName, IdAboutBy, IdAboutText, IdAboutUrl, IdUpdates, IdGitHub, IdReleases, IdBack,
    IdLast = 190,
    IdTrayOpen = 200, IdTrayToggle, IdTrayQuit, IdTrayRefresh
};

constexpr wchar_t kRepoUrl[] = L"https://github.com/xSablex/sb-crosshair";
constexpr wchar_t kReleasesUrl[] = L"https://github.com/xSablex/sb-crosshair/releases";

struct Swatch { const wchar_t* name; COLORREF color; };
constexpr Swatch kSwatches[] = {
    {L"SB red", RGB(255, 45, 70)}, {L"Green", RGB(0, 255, 102)}, {L"Cyan", RGB(0, 229, 255)},
    {L"Yellow", RGB(255, 230, 0)}, {L"Magenta", RGB(255, 64, 255)}, {L"White", RGB(255, 255, 255)},
    {L"Black", RGB(0, 0, 0)}};
constexpr int kSwatchCount = ARRAYSIZE(kSwatches);

inline float Maxf(float a, float b) { return a > b ? a : b; }

HINSTANCE gInst;
HWND gOverlay, gSettings;
HFONT gFont, gBold, gTitle;
HICON gTrayIcon, gHeaderIcon, gBigIcon, gSmallIcon, gLogo;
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
    gS.style = IniInt(L"Style", d.style);
    gS.color = (COLORREF)IniInt(L"Color", (int)d.color);
    gS.size = IniInt(L"Size", d.size);
    gS.thickness = IniInt(L"Thickness", d.thickness);
    gS.gap = IniInt(L"Gap", d.gap);
    gS.opacity = IniInt(L"Opacity", d.opacity);
    gS.dot = IniInt(L"CentreDot", d.dot) != 0;
    gS.visible = IniInt(L"Visible", d.visible) != 0;
    gS.animations = IniInt(L"Animations", d.animations) != 0;
    GetPrivateProfileStringW(L"Crosshair", L"Display", L"", gS.display, ARRAYSIZE(gS.display), gIni);
    gWinX = IniInt(L"WindowX", CW_USEDEFAULT);
    gWinY = IniInt(L"WindowY", CW_USEDEFAULT);
    Sanitise(gS);
}

bool Save() {
    char buf[512];
    const int n = snprintf(buf, sizeof buf,
        "[Crosshair]\r\nStyle=%d\r\nColor=%lu\r\nSize=%d\r\nThickness=%d\r\nGap=%d\r\nOpacity=%d\r\n"
        "CentreDot=%d\r\nVisible=%d\r\nAnimations=%d\r\nDisplay=%ls\r\nWindowX=%d\r\nWindowY=%d\r\n",
        gS.style, (unsigned long)gS.color, gS.size, gS.thickness, gS.gap, gS.opacity, gS.dot, gS.visible, gS.animations,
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
    MarkerBitmap(const Settings& s, UINT dpi) {
        g = Measure(s, dpi);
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
        Rasterise(s, g, (DWORD*)bits);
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
    const MarkerBitmap m(gS, dx);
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

// Puts the overlay back above other topmost windows. Never activates it or touches another window.
void RaiseOverlay() {
    if (!gS.visible) return;
    // Leave exclusive-fullscreen applications alone; Windows reports them here.
    QUERY_USER_NOTIFICATION_STATE state;
    if (SUCCEEDED(SHQueryUserNotificationState(&state)) && state == QUNS_RUNNING_D3D_FULL_SCREEN) return;
    SetWindowPos(gOverlay, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

// Windows calls this, in our own process, when a different window becomes active. One delayed retry
// covers applications that make themselves topmost just after activating.
void CALLBACK OnForegroundChange(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) {
    if (!gS.visible) return;
    RaiseOverlay();
    SetTimer(gOverlay, kRaiseTimer, 250, nullptr);
}

// ---- tray --------------------------------------------------------------------------------------

void Tray(DWORD action) {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof n;
    n.hWnd = gOverlay;
    n.uID = 1;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    n.uCallbackMessage = kMsgTray;
    n.hIcon = gTrayIcon;
    wcscpy(n.szTip, L"SB | Crosshair");
    Shell_NotifyIconW(action, &n);
}

#include "settings_window.h"

void TrayMenu() {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, IdTrayOpen, L"Settings");
    AppendMenuW(m, MF_STRING | (gS.visible ? MF_CHECKED : 0), IdTrayToggle, L"Show marker");
    AppendMenuW(m, MF_STRING, IdTrayRefresh, L"Refresh overlay");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, IdTrayQuit, L"Quit");
    SetMenuDefaultItem(m, IdTrayOpen, FALSE);
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(gOverlay);  // Required by Windows so the menu closes on an outside click.
    TrackPopupMenu(m, TPM_RIGHTBUTTON, p.x, p.y, 0, gOverlay, nullptr);  // Sends WM_COMMAND
    DestroyMenu(m);
}

void OnTrayCommand(int id) {
    switch (id) {
        case IdTrayOpen: OpenSettings(SW_SHOWNORMAL); break;
        case IdTrayToggle: gS.visible = !gS.visible; Changed(); break;
        case IdTrayRefresh:  // Redraw, re-centre and bring back to the front.
            ShowWindow(gOverlay, SW_HIDE);
            UpdateOverlay();
            SyncControls();
            break;
        case IdTrayQuit: DestroyWindow(gOverlay); break;
    }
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
            if (wp == kRaiseTimer) { KillTimer(w, kRaiseTimer); RaiseOverlay(); }
            return 0;
        case kMsgTrim:
            if (!gSettings) SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
            return 0;
        case WM_COMMAND: OnTrayCommand(LOWORD(wp)); return 0;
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

bool Register(const wchar_t* name, WNDPROC proc) {
    WNDCLASSEXW c{};
    c.cbSize = sizeof c;
    c.lpfnWndProc = proc;
    c.hInstance = gInst;
    c.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    c.hIcon = LoadIconW(gInst, MAKEINTRESOURCEW(1));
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
    gTrayIcon = LoadAppIcon(GetSystemMetrics(SM_CXSMICON));
    gTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    if (!Register(kOverlayClass, OverlayProc) || !Register(kSettingsClass, SettingsProc) ||
        !Register(kPreviewClass, PreviewProc))
        return 1;
    gOverlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                               kOverlayClass, L"SB | Crosshair overlay", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
    if (!gOverlay) return 1;
    UpdateOverlay();
    Tray(NIM_ADD);
    // Out-of-context: notifications arrive through our message loop and no code enters other processes.
    HWINEVENTHOOK events = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, OnForegroundChange,
                                           0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    OpenSettings(show);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (gSettings && IsDialogMessageW(gSettings, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (events) UnhookWinEvent(events);
    return 0;
}
