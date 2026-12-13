# SB | Crosshair

A small click-through crosshair for 64-bit Windows 10 (1703 or later) and 11. Made by [xSablex](https://github.com/xSablex) for SB Studios.

[Download SBCrosshair.exe](https://github.com/xSablex/sb-crosshair/releases/latest), put it in its own folder and run it. Pick a style and adjust the colour, size, thickness, gap and opacity. Settings are saved beside the exe. Closing the window leaves the crosshair running. Use the tray icon to reopen settings, refresh the overlay or quit.

Use windowed or borderless mode. Check your game's rules before using an overlay.

The exe is unsigned. To check your download, compare the result with `SHA256SUMS.txt` on the release page.

```powershell
Get-FileHash .\SBCrosshair.exe
```

For a Start menu shortcut, put [install.ps1](install.ps1) and `SBCrosshair.exe.sha256` beside the exe, then run the script. Run it with `-Uninstall` to remove the shortcut, app and settings.

## Build

With a MinGW-w64 `clang++` on your PATH, run `.\build.ps1 -Test`. The exe goes in `release\`. Use `-Compiler` to point to your compiler if needed.

[MIT licence](LICENSE) · [SB branding](BRANDING.md) · [Security](SECURITY.md) · [Report a bug](https://github.com/xSablex/sb-crosshair/issues)
