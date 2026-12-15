# SB | Crosshair

**Built by SB Studios. Lightweight. Customisable. No unnecessary bullshit.**

A native, click-through crosshair overlay for 64-bit Windows 10 (1703 or later) and Windows 11.

---

## ⬇️ DOWNLOAD SB | CROSSHAIR

### [📥 CLICK HERE TO DOWNLOAD — SBCrosshair.exe](https://github.com/xSablex/sb-crosshair/releases/latest/download/SBCrosshair.exe)

**Yes, that's the actual download. You do not need to download the source code.**

| Platform | Installation | Price |
| :--- | :--- | :--- |
| Windows 10 / 11 (64-bit) | Portable — no installer required | Free |

### How to install

1. Click the download link above.
2. Put `SBCrosshair.exe` in its own folder.
3. Double-click `SBCrosshair.exe`.
4. Choose your crosshair, customise it and you're sorted.

**That's literally it.** No ZIP extraction, no compiling, no account and no admin rights required.

> [!IMPORTANT]
> If you're downloading manually, go to [Releases](https://github.com/xSablex/sb-crosshair/releases/latest), scroll down to **Assets** and select **SBCrosshair.exe**. Not "Source code (zip)", not "Source code (tar.gz)" and not the checksum files.

---

## 🎯 Features

- Five crosshair styles: Classic, Dot, Circle, T-shape and X.
- Custom colour, size, thickness, gap and opacity.
- Click-through overlay with multi-monitor support.
- No tracking, no installer and no account required.
- Settings saved locally beside the executable.

## ⚙️ Using SB | Crosshair

Closing the settings window leaves the crosshair running. Use the system tray icon to reopen settings, refresh the overlay or quit completely.

Use **windowed or borderless fullscreen** mode. The overlay does not display over exclusive fullscreen. Check your game's rules before using any overlay.

## 🔐 Download verification

The executable is unsigned, so Windows may show a security warning. Verify your download against `SHA256SUMS.txt` on the [official release page](https://github.com/xSablex/sb-crosshair/releases/latest):

```powershell
Get-FileHash .\SBCrosshair.exe
```

Only run the file if you trust its source and the hash matches.

## Optional Start menu shortcut

For a Start menu shortcut, put [install.ps1](install.ps1) and `SBCrosshair.exe.sha256` beside the executable, then run the script. Run it with `-Uninstall` to remove the shortcut, app and settings.

## Build from source

This is for developers, not regular users. If you just want the crosshair, use the download link at the top.

With a MinGW-w64 `clang++` on your PATH, run `.\build.ps1 -Test`. The executable goes in `release\`. Use `-Compiler` to point to your compiler if needed.

---

**SB Studios · Developed by [xSablex](https://github.com/xSablex)**

[MIT licence](LICENSE) · [SB branding](BRANDING.md) · [Security](SECURITY.md) · [Report a bug](https://github.com/xSablex/sb-crosshair/issues)
