# Security

## Reporting a problem

Please report vulnerabilities privately with **Report a vulnerability** on this repository's Security tab, not in a public issue. Only the latest release is supported.

## What the program does

- Creates its own transparent overlay window, settings window and tray icon.
- Reads and writes one settings file, `SBCrosshair.ini`, in its own folder. While saving, it briefly uses `SBCrosshair.ini.t`.
- Asks Windows to notify it when a different window becomes active (`SetWinEventHook`, out of context), so it can bring the marker back to the front. The notification arrives in the program's own process; no code enters other programs, and the program doesn't read their titles or contents.
- Runs with normal user rights.

## What it doesn't do

- Inject code, install input hooks or drivers, or open or read other processes.
- Use the network, collect data or update itself.
- Start with Windows or store anything in the registry.
- Pack or obfuscate the executable.
- Hide from, or interfere with, anti-cheat software. It leaves the marker alone while Windows reports an exclusive-fullscreen application.

## Project controls

Changes to `main` need a pull request approved by the owner, and force pushes and deletion are blocked. Only the owner can create release tags. The rules are in `.github/rulesets`.

## Running it safely

- Download only from this repository's Releases page and check the SHA-256 checksum. The program is not code-signed.
- Keep it in its own folder. Like most portable programs, it could load a malicious DLL placed beside it, so don't run it from a shared or cluttered download folder.
