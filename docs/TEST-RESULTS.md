# Test results: 1.0.0

Run on 13 December 2026 against the release build.

- SHA-256: `c161eddb32b78419f7253f8f8ec50a07db25319602202fffa270b0556ea7fc78`
- Size: 171,008 bytes, about half of it the logo icon
- Compiler: clang 20.1.3, x64 MinGW-w64 target, `-Wall -Wextra -Werror`
- System: Windows 11 Pro build 26300, with a 2560x1440 primary display at 125% and a 1920x1080 secondary at 100%

## Results

| Suite | Result |
|---|---|
| Unit tests (90,000 style, size, thickness, gap, dot and DPI combinations, plus the shape of each style, opacity and limits) | 19/19 passed |
| Live checks on the secondary display | 38/38 passed |
| Live checks on a hidden Win32 desktop (first launch, primary display, second copy, animation, handle use, reset, damaged settings) | 14/14 passed |

Development runs found and fixed two application problems: thick X markers with a large gap could vanish, and the lighting used too much CPU. Other failures came from the test harness, or from the owner using the test display while the checks ran. The harness now repeats the visible checks when that happens. The results above are from one complete run with no repeats.

## Resource use

Idle states were measured for 20 seconds each with the marker shown.

| State | Working set | Private working set | CPU time |
|---|---|---|---|
| Settings open | 15.0 MB | 4.2 MB | 0 ms |
| Settings minimised | 14.9 MB | 4.1 MB | 0 ms |
| Settings closed | 14.9 MB | 4.1 MB | 0 ms |

- **Lighting:** moving the mouse constantly over the settings window used 24% of one processor core at about twice the normal frame rate. Normal use should be roughly half that. It drops to zero when the mouse stops or the window is minimised or closed.
- **Handles:** GDI and USER handle counts did not grow over 6,000 setting changes.
- **Network:** no endpoints, and no socket or HTTP libraries loaded.

## Not tested

- Any actual game, exclusive fullscreen or anti-cheat software. Borderless rendering was checked with a plain full-screen window.
- A visible marker on the primary display. Its position and scaling were checked on a hidden desktop.
- A real resolution or scaling change. The Windows display-change message was simulated.
- Topmost recovery with real applications. It was checked with a test window and a simulated foreground-change event.
- Physical mouse and keyboard input, the tray menu's appearance and the custom colour dialog. Click-through was checked with a Windows hit test, and controls were driven by window messages.
- Windows 10, HDR, and runs longer than a few minutes.
