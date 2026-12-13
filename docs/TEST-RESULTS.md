# Test results: 1.0.0

13 December 2026, Windows 11 Pro build 26300, with a 1440p primary monitor at 125% and a 1080p second monitor at 100%.

- SHA-256: `84a700f8084a6354328d1705ab7e02d527893b36c119b64dda61eef402962764`
- Size: 175,104 bytes
- Built with clang 20.1.3. Rebuilding gives an identical file.

| Tests | Passed |
|---|---|
| Unit (90,000 size, style and scaling combinations) | 19/19 |
| Live, on the second monitor | 41/41 |
| Live, on a hidden desktop | 14/14 |

| Idle for 20 seconds | RAM | CPU |
|---|---|---|
| Settings open | 15.2 MB | 0 ms |
| Settings minimised | 15.1 MB | 0 ms |
| Settings closed | 0.5 MB | 0 ms |

RAM is the working set. An earlier build reached about 22 MB in everyday use, most of it shared Windows libraries. When you close settings, the app asks Windows to take back memory it isn't using. Moving the mouse around the settings window uses some CPU for the lighting: 27% of one core at about twice the normal frame rate.

No network connections were open, and no networking libraries were loaded.

## Not tested

- Real games, anti-cheat software and exclusive fullscreen
- Windows 10 and HDR
- A real resolution or scaling change (simulated only)
- The tray menu, colour picker and browser links, which need a person to click them
- Running for more than a few minutes
