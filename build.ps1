# Builds release\SBCrosshair.exe (x64) and its SHA-256 file. No downloads, no elevation.
# Needs a clang++ with the MinGW-w64 x64 target; pass -Compiler or put it on PATH.
param([string]$Compiler = "", [switch]$Test)
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
if (-not $Compiler) {
    $found = Get-Command clang++ -ErrorAction SilentlyContinue
    $Compiler = if ($found) { $found.Source } else { "$env:ProgramFiles\Windhawk\Compiler\bin\clang++.exe" }
}
if (-not (Test-Path -LiteralPath $Compiler)) { throw "clang++ not found. Pass -Compiler <path>." }
$common = @("--target=x86_64-w64-mingw32", "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror",
    "-DUNICODE", "-D_UNICODE", "-DWIN32_LEAN_AND_MEAN", "-D_WIN32_WINNT=0x0A00", "-fno-exceptions", "-fno-rtti", "-static")

if ($Test) {
    $t = Join-Path $root "tests\test_marker.exe"
    & $Compiler @common (Join-Path $root "tests\test_marker.cpp") -o $t
    if ($LASTEXITCODE) { throw "Test build failed" }
    & $t
    $code = $LASTEXITCODE
    Remove-Item -LiteralPath $t
    if ($code) { throw "Unit tests failed" }
}

New-Item -ItemType Directory -Force (Join-Path $root "release") | Out-Null
$exe = Join-Path $root "release\SBCrosshair.exe"
& $Compiler @common -municode -mwindows -s "-Wl,--no-insert-timestamp" (Join-Path $root "src\main.cpp") -o $exe `
    -luser32 -lgdi32 -lshell32 -lcomctl32 -lcomdlg32 -ldwmapi -lshcore -lole32
if ($LASTEXITCODE) { throw "Build failed" }

# This toolchain has no resource compiler, so embed the manifest, icon and version info with UpdateResource.
Add-Type -TypeDefinition @"
using System; using System.IO; using System.Text; using System.ComponentModel; using System.Runtime.InteropServices;
public static class Res {
  [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)] static extern IntPtr BeginUpdateResource(string f, bool del);
  [DllImport("kernel32.dll", SetLastError=true)] static extern bool UpdateResource(IntPtr h, IntPtr type, IntPtr name, ushort lang, byte[] d, int n);
  [DllImport("kernel32.dll", SetLastError=true)] static extern bool EndUpdateResource(IntPtr h, bool discard);
  static byte[] Node(string key, byte[] val, int valLen, bool text, params byte[][] kids) {
    var m = new MemoryStream(); var w = new BinaryWriter(m);
    w.Write((ushort)0); w.Write((ushort)valLen); w.Write((ushort)(text ? 1 : 0)); w.Write(Encoding.Unicode.GetBytes(key + "\0"));
    while (m.Length % 4 != 0) w.Write((byte)0);
    w.Write(val);
    foreach (var k in kids) { while (m.Length % 4 != 0) w.Write((byte)0); w.Write(k); }
    var b = m.ToArray(); b[0] = (byte)b.Length; b[1] = (byte)(b.Length >> 8); return b;
  }
  static byte[] Str(string k, string v) { return Node(k, Encoding.Unicode.GetBytes(v + "\0"), v.Length + 1, true); }
  static byte[] Version() {
    var f = new MemoryStream(); var w = new BinaryWriter(f);
    foreach (uint u in new uint[] { 0xFEEF04BD, 0x10000, 0x10000, 0, 0x10000, 0, 0x3F, 0, 0x40004, 1, 0, 0, 0 }) w.Write(u);
    var none = new byte[0];
    return Node("VS_VERSION_INFO", f.ToArray(), 52, false,
      Node("StringFileInfo", none, 0, true, Node("080904B0", none, 0, true,
        Str("CompanyName", "SB Studios"), Str("FileDescription", "SB | Crosshair"), Str("FileVersion", "1.0.0"),
        Str("InternalName", "SBCrosshair"), Str("OriginalFilename", "SBCrosshair.exe"),
        Str("ProductName", "SB | Crosshair"), Str("ProductVersion", "1.0.0"))),
      Node("VarFileInfo", none, 0, true, Node("Translation", new byte[] { 0x09, 0x08, 0xB0, 0x04 }, 4, false)));
  }
  public static void Embed(string exe, byte[] manifest, byte[] ico) {
    var h = BeginUpdateResource(exe, false); if (h == IntPtr.Zero) throw new Win32Exception();
    var v = Version();
    if (!UpdateResource(h, (IntPtr)24, (IntPtr)1, 1033, manifest, manifest.Length)) throw new Win32Exception();
    if (!UpdateResource(h, (IntPtr)16, (IntPtr)1, 2057, v, v.Length)) throw new Win32Exception();
    int n = BitConverter.ToUInt16(ico, 4); var g = new MemoryStream(); g.Write(ico, 0, 6);
    for (int i = 0; i < n; i++) {
      int e = 6 + 16 * i, len = BitConverter.ToInt32(ico, e + 8), off = BitConverter.ToInt32(ico, e + 12);
      var img = new byte[len]; Array.Copy(ico, off, img, 0, len);
      if (!UpdateResource(h, (IntPtr)3, (IntPtr)(i + 1), 1033, img, len)) throw new Win32Exception();
      g.Write(ico, e, 12); g.WriteByte((byte)(i + 1)); g.WriteByte(0);
    }
    if (!UpdateResource(h, (IntPtr)14, (IntPtr)1, 1033, g.ToArray(), (int)g.Length)) throw new Win32Exception();
    if (!EndUpdateResource(h, false)) throw new Win32Exception();
  }
}
"@
[Res]::Embed($exe, [IO.File]::ReadAllBytes((Join-Path $root "res\app.manifest")), [IO.File]::ReadAllBytes((Join-Path $root "res\app.ico")))

$hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $exe).Hash.ToLower()
[IO.File]::WriteAllText("$exe.sha256", "$hash  SBCrosshair.exe`n")
"Built $exe ($((Get-Item -LiteralPath $exe).Length) bytes)"
"SHA-256 $hash"
