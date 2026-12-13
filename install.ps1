# Installs SB | Crosshair for the current user only and adds it to the Start menu.
# No administrator rights, no registry changes, no automatic start.
#   install.ps1              install or update
#   install.ps1 -Uninstall   remove the program, its settings and the shortcut
param([switch]$Uninstall)
$ErrorActionPreference = "Stop"
$target = Join-Path $env:LOCALAPPDATA "Programs\SB Crosshair"
$shortcut = Join-Path ([Environment]::GetFolderPath("Programs")) "SB Crosshair.lnk"
$exe = Join-Path $target "SBCrosshair.exe"

if (Get-Process SBCrosshair -ErrorAction SilentlyContinue) { throw "SB | Crosshair is running. Quit it from the tray icon first." }

if ($Uninstall) {
    foreach ($f in $shortcut, $exe, (Join-Path $target "SBCrosshair.ini")) { if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f } }
    if ((Test-Path -LiteralPath $target) -and -not (Get-ChildItem -LiteralPath $target -Force)) { Remove-Item -LiteralPath $target }
    "SB | Crosshair was removed."
    return
}

$source = @("$PSScriptRoot\SBCrosshair.exe", "$PSScriptRoot\release\SBCrosshair.exe") | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (-not $source) { throw "SBCrosshair.exe was not found next to this script or in release\." }
if (-not (Test-Path -LiteralPath "$source.sha256")) { throw "SBCrosshair.exe.sha256 is missing, so the program can't be checked." }
$expected = ((Get-Content -LiteralPath "$source.sha256" -TotalCount 1) -split "\s+")[0]
if ((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne $expected) { throw "SBCrosshair.exe doesn't match its checksum. Nothing was installed." }

New-Item -ItemType Directory -Force $target | Out-Null
Copy-Item -LiteralPath $source -Destination $exe -Force
$link = (New-Object -ComObject WScript.Shell).CreateShortcut($shortcut)
$link.TargetPath = $exe
$link.WorkingDirectory = $target
$link.IconLocation = "$exe,0"
$link.Description = "Crosshair overlay by SB Studios"
$link.Save()
"Installed to $target"
"Start menu shortcut: $shortcut"
