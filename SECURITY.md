# Security

Found a vulnerability? Use **Report a vulnerability** on the Security tab, not a public issue. Only the latest release is supported.

## What it does

- Draws its own transparent window, settings window and tray icon, with normal user rights.
- Reads and writes one file, `SBCrosshair.ini`, in its own folder.
- Asks Windows to tell it when you switch windows (`SetWinEventHook`, out of context) so it can bring the crosshair back to the front. Nothing is loaded into other programs.
- Opens this repository in your browser when you click a link on the About page. It never goes online by itself.

## What it doesn't do

- No injection, drivers or keyboard and mouse hooks, and no reading of other programs' memory.
- No telemetry, auto-update, auto-start or registry entries.
- No packing or obfuscation, and no attempt to hide from anti-cheat.

## Staying safe

Only download it from this repository, and check the SHA-256. Keep it in its own folder: like most portable apps, it could load a malicious DLL placed beside it.
