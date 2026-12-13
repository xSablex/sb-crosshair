<p align="center"><img src="docs/banner.svg" alt="SB | Crosshair" width="100%"></p>

A lightweight, customisable crosshair overlay for Windows by **SB Studios / xSABLEX**. It draws a static marker at the centre of your screen as an accessibility and visual-reference aid, for applications and games that permit overlays.

Version 1.0.0 · Windows 10/11 x64 · native C++17 and Win32 · no installer

## Features

- Centred on the Windows primary display by default, whichever window is active. You can choose another display.
- Click-through: the marker never takes mouse or keyboard focus.
- Colour presets and a custom colour picker, plus size, thickness, centre gap, opacity and centre dot.
- Live preview on dark, mid and light backgrounds.
- Per-monitor DPI scaling, with automatic re-centring when the resolution or display layout changes.
- Settings saved in a plain text file next to the program.
- Redraws only when something changes. It used 11.4 MB of RAM and no measurable CPU time at idle in [testing](docs/TEST-RESULTS.md).

<p align="center"><img src="docs/settings.png" alt="Settings window with live preview, colour swatches and sliders" width="456"></p>

## Install

1. Download `SBCrosshair.exe` and `SBCrosshair.exe.sha256` from this repository's Releases page.
2. Check the download in PowerShell. The result should match the `.sha256` file:
   ```powershell
   Get-FileHash .\SBCrosshair.exe -Algorithm SHA256
   ```
3. Put the program in its own folder that you can write to (not `Program Files`) and run it.

The program is not code-signed, so Windows SmartScreen may warn you. If the checksum doesn't match, don't run it.

To remove it, quit the program and delete the folder. It writes nothing anywhere else.

## Use

- Changes apply immediately and are saved automatically.
- Closing the settings window keeps the marker running. Click the tray icon to reopen settings, or right-click it for Show marker and Quit.
- Running the program again opens the settings of the copy already running.
- Set **Size** to 0 for a dot with no lines.
- **Reset defaults** restores the appearance and the primary display. It doesn't change whether the marker is shown.

## Compatibility and limits

- **Works with:** the desktop, windowed applications and borderless-windowed games.
- **Exclusive fullscreen:** the marker isn't shown. Use the game's borderless mode if it has one. The program doesn't try to work around this.
- **Always-on-top windows:** another topmost window opened later can cover the marker. Turn Show marker off and on to bring it back to the front.
- **Game and tournament rules:** some don't allow overlays or crosshair aids, even external ones. Check the rules first; the choice and the risk are yours. The program makes no attempt to hide from anti-cheat software.
- **Centring:** if the display is an even number of pixels wide and the line is an odd number thick (or the reverse), the true centre falls between pixels and the marker sits half a pixel off.
- **Windows version:** needs Windows 10 version 1703 or later. Version 1.0.0 was tested on Windows 11 only.
- **HDR:** not tested. Colours may look different.

## Privacy and security

No injection, hooks, drivers, access to other processes' memory, administrator rights, network code, telemetry, auto-start, registry settings or packing. There is no updater: new versions appear only as GitHub Releases. See [SECURITY.md](SECURITY.md).

## Build

You need `clang++` with the MinGW-w64 x64 target (for example [llvm-mingw](https://github.com/mstorsjo/llvm-mingw)). The script downloads nothing.

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1 -Test
```

Pass `-Compiler <path to clang++.exe>` if it isn't on `PATH`. Output goes to `release\`. The same compiler version gives a byte-identical file; 1.0.0 was built with clang 20.1.3.

`tests\test-live.ps1` runs the live checks. They need a second display, and cover it for a few seconds.

| Path | Contents |
|---|---|
| `src/marker.h` | Settings limits, marker geometry and drawing |
| `src/main.cpp` | Overlay, settings window, tray icon and saving |
| `res/app.manifest` | DPI awareness and non-administrator execution level |
| `tests/` | Unit and live tests |

## Feedback

Please report bugs and suggestions in GitHub Issues. Include your Windows version, display resolution and scaling.
