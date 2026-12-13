<p align="center"><img src="docs/logo.png" alt="SB Crosshair" width="300"></p>

# SB | Crosshair

### [⬇ Download Latest Release](https://github.com/xSablex/sb-crosshair/releases/latest)

A small crosshair overlay for Windows. It sits in the centre of your screen, clicks pass straight through it, and it stays out of your way.

Made by [xSablex](https://github.com/xSablex) for SB Studios.

<p align="center">
  <img src="docs/settings.png" alt="Settings window" width="380">
  <img src="docs/settings-circle.png" alt="Circle style in green" width="380">
</p>

- Five styles: Classic, Dot, Circle, T-shape and X
- Any colour, with size, thickness, gap and opacity sliders
- Works on any monitor and handles display scaling
- One 170 KB exe. No installer, account, ads or tracking

## Download

Get `SBCrosshair.exe` from [Releases](https://github.com/xSablex/sb-crosshair/releases), put it in its own folder and run it. Settings are saved next to it.

Closing the window leaves the crosshair on. Use the tray icon to change it or quit.

The exe isn't code-signed, so Windows may show a warning. You can check it against `SHA256SUMS.txt` on the release page:

```powershell
Get-FileHash .\SBCrosshair.exe
```

Want it in your Start menu? Put [`install.ps1`](install.ps1) in the same folder as the exe and `SBCrosshair.exe.sha256`, then run:

```powershell
powershell -ExecutionPolicy Bypass -File .\install.ps1
```

It installs for your user only. Add `-Uninstall` to remove it.

## Good to know

- Use borderless or windowed mode. It won't show over exclusive fullscreen.
- **Some games and tournaments ban overlays. Check the rules first.**
- If something covers the crosshair, right-click the tray icon and choose **Refresh overlay**.
- Needs 64-bit Windows 10 (1703) or 11. So far it's only been tested on Windows 11.

It doesn't touch game files or memory, doesn't need admin, and has no network code. More in [SECURITY.md](SECURITY.md).

## Build it yourself

You need `clang++` for MinGW-w64, such as [llvm-mingw](https://github.com/mstorsjo/llvm-mingw).

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1 -Test
```

The exe ends up in `release\`. If clang isn't on your PATH, add `-Compiler <path to clang++.exe>`. Test results are [here](docs/TEST-RESULTS.md).

## Bugs and ideas

[Open an issue](https://github.com/xSablex/sb-crosshair/issues). Your Windows version, resolution and scaling help a lot.

## Licence

The code is [MIT](LICENSE). The SB name and logo are [not included](BRANDING.md).
