# Test results: 1.0.0

Run on 13 December 2026 against the release build.

- SHA-256: `cecfa4748dea3f739fee9221af0fad24c7dcfe19eff70d872f50c1213078e1f8`
- Size: 72,704 bytes
- Compiler: clang 20.1.3, x64 MinGW-w64 target, `-Wall -Wextra -Werror`
- System: Windows 11 Pro build 26300, with a 2560x1440 primary display at 125% and a 1920x1080 secondary at 100%

## Results

| Suite | Result |
|---|---|
| Unit tests (24,600 size, thickness, gap, dot and DPI combinations for symmetry and centring, plus opacity and limits) | 12/12 passed |
| Live checks on the secondary display | 24/24 passed |
| Live checks on a hidden Win32 desktop (first launch, primary display, second copy, reset, damaged settings) | 11/11 passed |
| Rebuild from the same source and compiler | Byte-identical |

The first live run had 9 failures, caused by the test harness: its backdrop window opened behind another window, and one check clicked before the controls existed. The harness was corrected and the whole suite rerun. The only application change between the runs was the header colour.

## Idle resource use

Each state was measured for 20 seconds with the marker shown.

| State | Working set | Private working set | CPU time |
|---|---|---|---|
| Settings open | 11.4 MB | 1.3 MB | 0 ms |
| Settings closed | 11.3 MB | 1.3 MB | 0 ms |

There were no network endpoints, and no socket or HTTP libraries were loaded. 1,000 consecutive setting changes leaked no GDI or USER handles.

## Not tested

- Any actual game, exclusive fullscreen or anti-cheat software. Borderless rendering was checked with a plain full-screen window.
- A visible marker on the primary display. Its position and scaling were checked on a hidden desktop.
- A real resolution or scaling change. The Windows display-change message was simulated.
- Physical mouse and keyboard input, the tray menu and the custom colour dialog. Click-through was checked with a Windows hit test, and controls were driven by window messages.
- Windows 10, HDR, and runs longer than a few minutes.
