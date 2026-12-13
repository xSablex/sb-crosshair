# Runs LiveTest.cs against a temporary copy of the release build, then measures idle resource use.
# Needs a secondary display for the visible checks; nothing visible is placed on the primary display.
param([int]$IdleSeconds = 30, [string]$Screenshot = "$PSScriptRoot\settings.png")
$ErrorActionPreference = "Stop"
if (Get-Process SBCrosshair -ErrorAction SilentlyContinue) { throw "SB | Crosshair is already running. Quit it first." }
$work = Join-Path ([IO.Path]::GetTempPath()) ("SBCrosshairTest" + $PID)
New-Item -ItemType Directory $work | Out-Null
$exe = Join-Path $work "SBCrosshair.exe"
Copy-Item "$PSScriptRoot\..\release\SBCrosshair.exe" $exe
"SHA-256 under test: " + (Get-FileHash $exe).Hash.ToLower()
"Windows " + [Environment]::OSVersion.Version
Add-Type -Path "$PSScriptRoot\LiveTest.cs" -ReferencedAssemblies System.Windows.Forms, System.Drawing
$code = 1
try {
    $code = [LiveTest]::Run($exe, $Screenshot)

    "-- Idle resources (marker shown on a secondary display)"
    $sec = [System.Windows.Forms.Screen]::AllScreens | Where-Object { -not $_.Primary } | Select-Object -First 1
    if ($sec) {
        [IO.File]::WriteAllText([IO.Path]::ChangeExtension($exe, ".ini"),
            "[Crosshair]`r`nDisplay=$($sec.DeviceName)`r`nWindowX=$($sec.Bounds.X + 40)`r`nWindowY=40`r`n")
        Add-Type -Namespace T -Name N -MemberDefinition '[DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c, string t); [DllImport("user32.dll")] public static extern bool ShowWindowAsync(IntPtr h, int c); [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);'
        $p = [LiveTest]::Start($exe, [NullString]::Value, 4)
        try {
            foreach ($state in "settings open", "settings minimised", "settings closed") {
                if ($state -eq "settings minimised") { [void][T.N]::ShowWindowAsync([T.N]::FindWindow("SBCrosshairSettings", [NullString]::Value), 7) }
                if ($state -eq "settings closed") { [void][T.N]::PostMessage([T.N]::FindWindow("SBCrosshairSettings", [NullString]::Value), 0x10, 0, 0) }
                Start-Sleep 4
                $p.Refresh(); $c0 = $p.TotalProcessorTime
                Start-Sleep $IdleSeconds
                $p.Refresh(); $cpu = ($p.TotalProcessorTime - $c0).TotalMilliseconds
                $priv = (Get-CimInstance Win32_PerfRawData_PerfProc_Process -Filter "IDProcess=$($p.Id)").WorkingSetPrivate
                "{0}: working set {1:N1} MB, private working set {2:N1} MB, private bytes {3:N1} MB, {4} threads, {5} ms CPU in {6} s" -f `
                    $state, ($p.WorkingSet64 / 1MB), ($priv / 1MB), ($p.PrivateMemorySize64 / 1MB), $p.Threads.Count, $cpu, $IdleSeconds
            }
            $net = @(Get-NetTCPConnection -OwningProcess $p.Id -ErrorAction SilentlyContinue).Count + @(Get-NetUDPEndpoint -OwningProcess $p.Id -ErrorAction SilentlyContinue).Count
            "Network endpoints: $net"
            "Socket/HTTP libraries loaded: " + (@($p.Modules | Where-Object { $_.ModuleName -match '^(ws2_32|winhttp|wininet|mswsock)' }).ModuleName -join ", ")
        } finally {
            [void][T.N]::PostMessage([T.N]::FindWindow("SBCrosshairOverlay", [NullString]::Value), 0x10, 0, 0)
            if (-not $p.WaitForExit(3000)) { $p.Kill() }
        }
    }
} finally { Remove-Item -LiteralPath $work -Recurse -Force }
exit $code
