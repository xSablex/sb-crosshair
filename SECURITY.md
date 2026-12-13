# Security

## Reporting a problem

Please report vulnerabilities privately with **Report a vulnerability** on this repository's Security tab, not in a public issue. Only the latest release is supported.

## What the program does

- Creates its own transparent overlay window, settings window and tray icon.
- Reads and writes one settings file, `SBCrosshair.ini`, in its own folder. While saving, it briefly uses `SBCrosshair.ini.t`.
- Runs with normal user rights.

## What it doesn't do

- Inject code, install hooks or drivers, or open or read other processes.
- Use the network, collect data or update itself.
- Start with Windows or store anything in the registry.
- Pack or obfuscate the executable.
- Hide from, or interfere with, anti-cheat software.

## Running it safely

- Download only from this repository's Releases page and check the SHA-256 checksum. The program is not code-signed.
- Keep it in its own folder. Like most portable programs, it could load a malicious DLL placed beside it, so don't run it from a shared or cluttered download folder.
