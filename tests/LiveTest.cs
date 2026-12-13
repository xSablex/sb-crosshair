// Live checks against the real executable. Uses window messages only: no real mouse or keyboard input.
// Phase A runs on a secondary display without activation. Phase B runs on a separate, never-shown
// Win32 desktop, so first-launch and primary-display behaviour is tested without disturbing the user.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows.Forms;

public static class LiveTest {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; public POINT(int x, int y) { X = x; Y = y; } }
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] public struct MONITORINFOEX {
    public int cb; public RECT mon, work; public uint flags; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dev; }
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct STARTUPINFO {
    public int cb; public string r1, desktop, title; public int x, y, cx, cy, ccx, ccy, fill, flags; public short show, r2; public IntPtr r3, i, o, e; }
  [StructLayout(LayoutKind.Sequential)] struct PROCINFO { public IntPtr p, t; public int pid, tid; }
  delegate bool MonProc(IntPtr m, IntPtr dc, ref RECT r, IntPtr l);
  [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext(IntPtr c);
  [DllImport("user32.dll")] static extern bool EnumDisplayMonitors(IntPtr dc, IntPtr clip, MonProc cb, IntPtr l);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool GetMonitorInfo(IntPtr m, ref MONITORINFOEX mi);
  [DllImport("shcore.dll")] static extern int GetDpiForMonitor(IntPtr m, int t, out uint x, out uint y);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindow(string c, string t);
  [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll", EntryPoint = "GetWindowLongPtrW")] static extern IntPtr GetWindowLongPtr(IntPtr h, int i);
  [DllImport("user32.dll")] static extern IntPtr WindowFromPoint(POINT p);
  [DllImport("user32.dll")] static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessageTimeout(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint ms, out IntPtr res);
  [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int cx, int cy, uint f);
  [DllImport("user32.dll")] static extern IntPtr GetWindowDpiAwarenessContext(IntPtr h);
  [DllImport("user32.dll")] static extern bool AreDpiAwarenessContextsEqual(IntPtr a, IntPtr b);
  [DllImport("user32.dll")] static extern uint GetGuiResources(IntPtr p, uint f);
  [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr CreateDesktop(string n, IntPtr d, IntPtr m, int f, uint a, IntPtr s);
  [DllImport("user32.dll", SetLastError = true)] static extern bool SetThreadDesktop(IntPtr d);
  [DllImport("user32.dll")] static extern bool CloseDesktop(IntPtr d);
  [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool CreateProcess(string a, string c, IntPtr pa, IntPtr ta, bool i, uint f, IntPtr e, string d, ref STARTUPINFO si, out PROCINFO pi);
  [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);

  [DllImport("user32.dll")] static extern void NotifyWinEvent(uint ev, IntPtr h, int obj, int child);
  [DllImport("user32.dll")] static extern IntPtr GetWindow(IntPtr h, uint cmd);
  [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int cmd);
  [DllImport("user32.dll")] static extern bool SendNotifyMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] static extern bool IsWindowEnabled(IntPtr h);
  static bool Above(IntPtr a, IntPtr b) { for (IntPtr h = GetWindow(b, 3); h != IntPtr.Zero; h = GetWindow(h, 3)) if (h == a) return true; return false; }
  static void Save(IntPtr h, string path) {
    RECT w; GetWindowRect(h, out w);
    using (var b = new Bitmap(w.R - w.L, w.B - w.T)) { using (var g = Graphics.FromImage(b)) { IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 2); g.ReleaseHdc(dc); } b.Save(path); }
  }
  static int Diff(string a, string b) {
    int n = 0; using (var x = new Bitmap(a)) using (var y = new Bitmap(b)) for (int j = 0; j < x.Height; j += 4) for (int i = 0; i < x.Width; i += 4) if (x.GetPixel(i, j) != y.GetPixel(i, j)) n++; return n;
  }
  // Simulates hovering over the Dot style tile. The real pointer does not move, so Windows reports "mouse left"
  // straight after each move; sending moves and animation ticks as one batch runs them before that arrives.
  static void FakeHover(IntPtr dlg) {
    for (int i = 0; i < 40; i++) { SendNotifyMessage(GetDlgItem(dlg, 121), 0x200, IntPtr.Zero, (IntPtr)((30 << 16) | 38)); SendNotifyMessage(dlg, 0x113, (IntPtr)3, IntPtr.Zero); }
  }
  // CPU used while the light is kept moving at full rate, as a percentage of one core.
  static double MovingCost(Process p, IntPtr dlg, int ms) {
    p.Refresh(); var c = p.TotalProcessorTime; var s = Stopwatch.StartNew(); int i = 0;
    while (s.ElapsedMilliseconds < ms) { i++; SendNotifyMessage(dlg, 0x200, IntPtr.Zero, (IntPtr)(((250 + i * 3 % 200) << 16) | (60 + i * 5 % 300))); SendNotifyMessage(dlg, 0x113, (IntPtr)3, IntPtr.Zero); Pump(30); }
    p.Refresh(); return (p.TotalProcessorTime - c).TotalMilliseconds * 100 / s.ElapsedMilliseconds;
  }
  // The real pointer or another window on the test display invalidates the visible checks, so report it.
  [DllImport("user32.dll")] static extern bool GetCursorPos(out POINT p);
  static volatile bool watching, busy; static volatile int watchPid; static volatile string last = "";
  [StructLayout(LayoutKind.Sequential)] struct LASTINPUT { public uint cb, time; }
  [DllImport("user32.dll")] static extern bool GetLastInputInfo(ref LASTINPUT l);
  [DllImport("user32.dll")] static extern short GetAsyncKeyState(int k);
  static void Watch(RECT m) {
    POINT c; IntPtr f = GetForegroundWindow();
    bool was = false;
    while (watching) {
      uint pid; IntPtr g = GetForegroundWindow(); GetWindowThreadProcessId(g, out pid); bool now = watchPid != 0 && pid == watchPid;
      if (now && !was) { var li = new LASTINPUT { cb = 8 }; GetLastInputInfo(ref li); var cn = new StringBuilder(64); GetClassName(g, cn, 64);
        Console.WriteLine("      app became foreground ({0}) after step '{1}'; last real user input {2} ms earlier, mouse button down: {3}", cn, last, (uint)Environment.TickCount - li.time, (GetAsyncKeyState(1) & 0x8001) != 0); }
      was = now; GetCursorPos(out c); if ((c.X >= m.L && c.X < m.R && c.Y >= m.T && c.Y < m.B) || GetForegroundWindow() != f) busy = true; Thread.Sleep(25); }
  }
  static double Cpu(Process p, int ms) { p.Refresh(); var c = p.TotalProcessorTime; Pump(ms); p.Refresh(); return (p.TotalProcessorTime - c).TotalMilliseconds; }

  class Backdrop : Form {
    protected override bool ShowWithoutActivation { get { return true; } }
    protected override CreateParams CreateParams { get { var c = base.CreateParams; c.ExStyle |= 0x08000000 | 0x80; return c; } }
  }

  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  static int pass, fail;
  static void Check(string name, bool ok, string detail) {
    last = name; if (ok) pass++; else fail++;
    Console.WriteLine("{0}  {1}{2}", ok ? "PASS" : "FAIL", name, detail == null ? "" : "  [" + detail + "]");
  }
  static List<KeyValuePair<IntPtr, MONITORINFOEX>> Monitors() {
    var l = new List<KeyValuePair<IntPtr, MONITORINFOEX>>();
    EnumDisplayMonitors(IntPtr.Zero, IntPtr.Zero, delegate(IntPtr m, IntPtr dc, ref RECT r, IntPtr p) {
      var mi = new MONITORINFOEX(); mi.cb = Marshal.SizeOf(mi); GetMonitorInfo(m, ref mi); l.Add(new KeyValuePair<IntPtr, MONITORINFOEX>(m, mi)); return true; }, IntPtr.Zero);
    return l;
  }
  static uint Dpi(IntPtr m) { uint x, y; GetDpiForMonitor(m, 0, out x, out y); return x; }
  static long Send(IntPtr h, uint m, long w, long l) { IntPtr r; SendMessageTimeout(h, m, (IntPtr)w, (IntPtr)l, 2, 3000, out r); return (long)r; }
  public static Process Start(string exe, string desktop, short show) {
    var si = new STARTUPINFO(); si.cb = Marshal.SizeOf(si); si.desktop = desktop; si.flags = 1; si.show = show; PROCINFO pi;
    if (!CreateProcess(exe, "\"" + exe + "\"", IntPtr.Zero, IntPtr.Zero, false, 0, IntPtr.Zero, Path.GetDirectoryName(exe), ref si, out pi)) throw new System.ComponentModel.Win32Exception();
    var p = Process.GetProcessById(pi.pid); IntPtr keep = p.Handle; CloseHandle(pi.t); CloseHandle(pi.p); return p;
  }
  static IntPtr WaitFor(string cls) { for (int i = 0; i < 60; i++) { IntPtr h = FindWindow(cls, null); if (h != IntPtr.Zero) return h; Thread.Sleep(50); } return IntPtr.Zero; }
  static void Pump(int ms) { var s = Stopwatch.StartNew(); while (s.ElapsedMilliseconds < ms) { Application.DoEvents(); Thread.Sleep(10); } }
  static void Click(IntPtr dlg, int id) { Send(GetDlgItem(dlg, id), 0xF5, 0, 0); }  // BM_CLICK
  // Same as a click, but without BM_CLICK's side effect of activating the window: used on the visible desktop.
  static void Command(IntPtr dlg, int id) {
    IntPtr c = GetDlgItem(dlg, id); if (id == 160 || id == 161 || id == 174) Send(c, 0xF1, 1 - Send(c, 0xF0, 0, 0), 0);  // BM_SETCHECK
    Send(dlg, 0x111, id, (long)c);
  }
  static void Slide(IntPtr dlg, int id, int v) { IntPtr t = GetDlgItem(dlg, id); Send(t, 0x405, 1, v); Send(dlg, 0x114, 5, (long)t); }  // TBM_SETPOS, WM_HSCROLL
  static Color Pixel(int x, int y) { using (var b = new Bitmap(1, 1)) using (var g = Graphics.FromImage(b)) { g.CopyFromScreen(x, y, 0, 0, b.Size); return b.GetPixel(0, 0); } }
  static bool Near(Color a, Color b) { return Math.Abs(a.R - b.R) <= 3 && Math.Abs(a.G - b.G) <= 3 && Math.Abs(a.B - b.B) <= 3; }
  static string S(RECT r) { return (r.R - r.L) + "x" + (r.B - r.T) + " at " + r.L + "," + r.T; }
  static bool Centred(IntPtr h, RECT m, out string d) {
    RECT r; GetWindowRect(h, out r); d = S(r) + " on " + S(m);
    return Math.Abs((r.L - m.L) - (m.R - r.R)) <= 1 && Math.Abs((r.T - m.T) - (m.B - r.B)) <= 1;
  }
  static bool OursInFront(Process p) { uint pid; GetWindowThreadProcessId(GetForegroundWindow(), out pid); return pid == p.Id; }
  static string Ini(string exe) { return Path.ChangeExtension(exe, ".ini"); }

  public static int Run(string exe, string shot) {
    SetThreadDpiAwarenessContext((IntPtr)(-4));
    var mons = Monitors();
    foreach (var m in mons) Console.WriteLine("Display {0}: {1}, {2} DPI{3}", m.Value.dev, S(m.Value.mon), Dpi(m.Key), (m.Value.flags & 1) == 1 ? ", primary" : "");
    var prim = mons.Find(delegate(KeyValuePair<IntPtr, MONITORINFOEX> m) { return (m.Value.flags & 1) == 1; });
    int si = mons.FindIndex(delegate(KeyValuePair<IntPtr, MONITORINFOEX> m) { return (m.Value.flags & 1) == 0; });
    if (si < 0) { Console.WriteLine("No secondary display: phase A skipped"); } else for (int attempt = 1; attempt <= 5; attempt++) {
      // Wait for a quiet moment; if the user was active on the test display and something failed, run it again.
      RECT m = mons[si].Value.mon; POINT c; var w = Stopwatch.StartNew();
      do { GetCursorPos(out c); Thread.Sleep(200); } while (w.ElapsedMilliseconds < 20000 && c.X >= m.L && c.X < m.R);
      int p0 = pass, f0 = fail; busy = false; watching = true;
      var t0 = new Thread(delegate() { SetThreadDpiAwarenessContext((IntPtr)(-4)); Watch(m); }); t0.Start();
      PhaseA(exe, shot, prim, mons[si]); watching = false; t0.Join();
      if (fail == f0 || !busy) break;
      Console.WriteLine("-- The user was active on the test display during attempt {0} ({1} failed); {2}", attempt, fail - f0, attempt < 5 ? "repeating phase A" : "giving up");
      if (attempt < 5) { pass = p0; fail = f0; }
    }
    var t = new Thread(delegate() { try { PhaseB(exe, prim); } catch (Exception e) { Check("phase B ran", false, e.Message); } });
    t.Start(); t.Join();
    Console.WriteLine("{0} passed, {1} failed", pass, fail);
    return fail;
  }

  static void PhaseA(string exe, string shot, KeyValuePair<IntPtr, MONITORINFOEX> prim, KeyValuePair<IntPtr, MONITORINFOEX> sec) {
    Console.WriteLine("-- Phase A: {0}, shown without activation", sec.Value.dev);
    RECT m = sec.Value.mon; string d;
    File.WriteAllText(Ini(exe), "[Crosshair]\r\nDisplay=" + sec.Value.dev + "\r\nWindowX=" + (m.L + 40) + "\r\nWindowY=" + (m.T + 40) + "\r\n");
    var bg = Color.FromArgb(0, 0, 128);
    var back = new Backdrop { FormBorderStyle = FormBorderStyle.None, StartPosition = FormStartPosition.Manual, BackColor = bg, ShowInTaskbar = false };
    var p = Start(exe, null, 4);  // SW_SHOWNOACTIVATE
    try {
      watchPid = p.Id; IntPtr ov = WaitFor("SBCrosshairOverlay"), dlg = WaitFor("SBCrosshairSettings");
      Check("starts with overlay and settings windows", ov != IntPtr.Zero && dlg != IntPtr.Zero, null);
      Pump(600);
      Check("launch does not take focus", !OursInFront(p), null);
      long ex = (long)GetWindowLongPtr(ov, -20);
      Check("overlay styles: layered, click-through, topmost, no-activate, tool window", (ex & 0x080800A8) == 0x080800A8, "0x" + ex.ToString("X"));
      Check("overlay is per-monitor-v2 DPI aware", AreDpiAwarenessContextsEqual(GetWindowDpiAwarenessContext(ov), (IntPtr)(-4)), null);
      Check("overlay centred on the chosen display", Centred(ov, m, out d), d);

      Save(dlg, shot);
      string lit = Path.Combine(Path.GetDirectoryName(exe), "lit.png"), rest = Path.Combine(Path.GetDirectoryName(exe), "rest.png");
      FakeHover(dlg); Pump(40); Save(dlg, lit); File.Copy(lit, Path.ChangeExtension(shot, null) + "-lit.png", true);
      int d1 = Diff(shot, lit); Pump(1500); Save(dlg, rest); int d2 = Diff(shot, rest);
      Check("burgundy lighting appears on hover and fades out afterwards", d1 > 500 && d2 == 0, d1 + " samples lit, " + d2 + " after fading");
      double cpu = Cpu(p, 3000); Check("animation stops when nothing is changing", cpu == 0, cpu + " ms CPU in 3 s");
      Command(dlg, 174); FakeHover(dlg); Pump(40); Save(dlg, rest); Command(dlg, 174); Pump(800); Save(dlg, lit);
      int tick = 0; using (var x = new Bitmap(shot)) using (var y = new Bitmap(rest)) for (int j = 0; j < x.Height; j += 4) for (int i = 0; i < x.Width; i += 4) if (x.GetPixel(i, j) != y.GetPixel(i, j) && j < 480) tick++;
      Check("UI animations option turns the lighting off and on", tick < 400 && Diff(shot, lit) == 0, tick + " samples differ (hover highlight only)");
      Command(dlg, 175); Pump(150); Save(dlg, Path.ChangeExtension(shot, null) + "-about.png");
      Check("About page replaces the settings controls", IsWindowVisible(GetDlgItem(dlg, 186)) && IsWindowVisible(GetDlgItem(dlg, 185)) && !IsWindowVisible(GetDlgItem(dlg, 140)) && !IsWindowVisible(GetDlgItem(dlg, 100)), null);
      Send(dlg, 0x111, 2, 0); Pump(150); Save(dlg, lit);
      Check("Esc returns from About to unchanged settings", IsWindowVisible(dlg) && Diff(shot, lit) == 0, null);
      cpu = MovingCost(p, dlg, 3000); Console.WriteLine("INFO  lighting in constant motion at about twice its normal frame rate: {0:F0}% of one core", cpu); Pump(1200);
      FakeHover(dlg); ShowWindow(dlg, 7); Pump(100); cpu = Cpu(p, 3000);
      Check("animation stops when the window is minimised mid-animation", cpu == 0, cpu + " ms CPU in 3 s");
      ShowWindow(dlg, 4); Pump(300);
      Check("restoring without activation does not take focus", !OursInFront(p), null);

      back.Show(); SetWindowPos(back.Handle, ov, m.L, m.T, m.R - m.L, m.B - m.T, 0x10); Pump(500);
      int cx = (m.L + m.R) / 2, cy = (m.T + m.B) / 2;
      Color c = Pixel(cx, cy);
      Check("marker visible over a borderless full-screen window", Near(c, Color.FromArgb(255, 45, 70)), c.ToString());
      Check("pixels around the marker are untouched", Near(Pixel(cx + 60, cy + 60), bg) && Near(Pixel(cx + 8, cy + 8), bg), null);
      Check("mouse hit test passes through to the window below", WindowFromPoint(new POINT(cx, cy)) == back.Handle, null);

      Slide(dlg, 140, 60); Slide(dlg, 141, 4); Slide(dlg, 142, 10); Pump(150); RECT r; GetWindowRect(ov, out r);
      Check("size slider resizes the marker", r.R - r.L == 60 && Centred(ov, m, out d), S(r));
      Check("gap slider clears the centre gap", Near(Pixel(cx + 8, cy), bg) && !Near(Pixel(cx + 20, cy), bg), null);
      Check("thickness slider widens the line", !Near(Pixel(cx + 20, cy + 1), bg) && !Near(Pixel(cx + 20, cy - 2), bg) && Near(Pixel(cx + 20, cy + 3), bg), null);
      Command(dlg, 111); Pump(150); c = Pixel(cx, cy);
      Check("colour swatch applies", Near(c, Color.FromArgb(0, 255, 102)), c.ToString());
      Slide(dlg, 143, 50); Pump(150); c = Pixel(cx, cy);
      Check("50% opacity blends with the background", Near(c, Color.FromArgb(0, 128, 115)), c.ToString());
      Command(dlg, 160); Pump(150);
      Check("centre dot turns off", Near(Pixel(cx, cy), bg), null);
      Command(dlg, 160); Command(dlg, 161); Pump(150);
      Check("hide removes the marker", !IsWindowVisible(ov) && Near(Pixel(cx, cy), bg), null);
      Command(dlg, 161); Pump(150);
      Check("show restores the marker", IsWindowVisible(ov) && !Near(Pixel(cx, cy), bg), null);

      var cover = new Backdrop { FormBorderStyle = FormBorderStyle.None, StartPosition = FormStartPosition.Manual, BackColor = Color.FromArgb(0, 96, 0), ShowInTaskbar = false };
      cover.Show(); SetWindowPos(cover.Handle, (IntPtr)(-1), m.L, m.T, m.R - m.L, m.B - m.T, 0x10); Pump(200);
      bool covered = Above(cover.Handle, ov) && Near(Pixel(cx, cy), cover.BackColor);
      Pump(1000); Check("a covered marker is not fought over while nothing changes (no polling)", covered && Above(cover.Handle, ov), null);
      NotifyWinEvent(3, cover.Handle, 0, 0); Pump(150);  // EVENT_SYSTEM_FOREGROUND, without changing the real foreground window
      Check("foreground-change event brings the marker back above a topmost window", covered && Above(ov, cover.Handle) && !Near(Pixel(cx, cy), cover.BackColor), null);
      NotifyWinEvent(3, cover.Handle, 0, 0); Pump(80); SetWindowPos(cover.Handle, (IntPtr)(-1), 0, 0, 0, 0, 0x13); bool again = Above(cover.Handle, ov); Pump(400);
      Check("delayed retry covers a window raised just after activation", again && Above(ov, cover.Handle), null);
      SetWindowPos(cover.Handle, (IntPtr)(-1), 0, 0, 0, 0, 0x13); again = Above(cover.Handle, ov); Send(ov, 0x111, 203, 0); Pump(100);
      Check("tray Refresh overlay brings the marker back", again && Above(ov, cover.Handle), null);
      Send(ov, 0x111, 201, 0); Send(ov, 0x111, 203, 0); NotifyWinEvent(3, cover.Handle, 0, 0); Pump(400);
      Check("refresh and recovery leave a hidden marker hidden", !IsWindowVisible(ov), null);
      Send(ov, 0x111, 201, 0); cover.Close(); Pump(150);
      Check("topmost recovery never took focus", !OursInFront(p), null);

      string[] names = { "Classic", "Dot", "Circle", "T-shape", "X" };
      // Expected at: centre, right, above, below, diagonal (size 60, thickness 4, gap 10, no centre dot except Dot)
      bool[][] want = { new[] { false, true, true, true, false }, new[] { true, false, false, false, false }, new[] { false, true, true, true, true },
                        new[] { false, true, false, true, false }, new[] { false, false, false, false, true } };
      Slide(dlg, 143, 100); Command(dlg, 160); Pump(100);
      for (int i = 0; i < 5; i++) {
        Command(dlg, 120 + i); Pump(450); int o = 27;
        int[][] at = { new[] { 0, 0 }, new[] { o, 0 }, new[] { 0, -o - 1 }, new[] { 0, o }, new[] { 20, 20 } }; bool ok = true; string got = "";
        for (int k = 0; k < 5; k++) { bool on = Near(Pixel(cx + at[k][0], cy + at[k][1]), Color.FromArgb(0, 255, 102)); got += on ? "1" : "0"; ok &= on == want[i][k]; }
        bool sliders = IsWindowEnabled(GetDlgItem(dlg, 140)) == (i != 1) && IsWindowEnabled(GetDlgItem(dlg, 142)) == (i != 1 && i != 2);
        Check("style " + names[i] + " draws correctly and enables the right controls", ok && sliders && Centred(ov, m, out d), got);
        Save(dlg, Path.ChangeExtension(shot, null) + "-" + i + ".png");
      }
      Slide(dlg, 143, 50); Command(dlg, 120); Command(dlg, 160); Pump(100);

      SetWindowPos(ov, IntPtr.Zero, m.L + 100, m.T + 100, 0, 0, 0x15); GetWindowRect(ov, out r);
      bool moved = r.L == m.L + 100; Send(ov, 0x7E, 32, 0);
      Check("display-change message re-centres a displaced marker (simulated)", moved && Centred(ov, m, out d), d);

      Slide(dlg, 140, 48); Command(dlg, 124); Command(dlg, 174); Pump(800);
      string ini = File.ReadAllText(Ini(exe));
      Check("settings saved to the INI file", ini.Contains("Animations=0\r") && ini.Contains("Style=4\r") && ini.Contains("Size=48\r") && ini.Contains("Thickness=4\r") && ini.Contains("Gap=10\r") && ini.Contains("Opacity=50\r"), null);
      Send(dlg, 0x10, 0, 0); Pump(200);
      Check("closing settings keeps the marker running", FindWindow("SBCrosshairSettings", null) == IntPtr.Zero && IsWindowVisible(ov) && !p.HasExited, null);
      Check("never took focus during the test", !OursInFront(p), null);
      Send(ov, 0x10, 0, 0);
      Check("overlay exits cleanly", p.WaitForExit(3000) && p.ExitCode == 0, null);

      p = Start(exe, null, 4); ov = WaitFor("SBCrosshairOverlay"); dlg = WaitFor("SBCrosshairSettings"); Pump(300);
      SetWindowPos(back.Handle, ov, 0, 0, 0, 0, 0x13); Pump(300);
      GetWindowRect(ov, out r);
      Check("settings restored after restart", r.R - r.L == 48 && Send(GetDlgItem(dlg, 174), 0xF0, 0, 0) == 0 && Near(Pixel(cx, cy), Color.FromArgb(0, 128, 115)), S(r));
      Command(dlg, 164);
      Check("Quit button exits with code 0", p.WaitForExit(3000) && p.ExitCode == 0, null);
    } finally { back.Close(); if (!p.HasExited) p.Kill(); }
  }

  static void PhaseB(string exe, KeyValuePair<IntPtr, MONITORINFOEX> prim) {
    Console.WriteLine("-- Phase B: hidden Win32 desktop, nothing shown on screen");
    SetThreadDpiAwarenessContext((IntPtr)(-4));
    string name = "SBCrosshairTest" + Process.GetCurrentProcess().Id; string d;
    IntPtr desk = CreateDesktop(name, IntPtr.Zero, IntPtr.Zero, 0, 0x10000000, IntPtr.Zero);
    if (desk == IntPtr.Zero || !SetThreadDesktop(desk)) throw new System.ComponentModel.Win32Exception();
    File.Delete(Ini(exe));
    var p = Start(exe, "WinSta0\\" + name, 1);
    try {
      IntPtr ov = WaitFor("SBCrosshairOverlay"), dlg = WaitFor("SBCrosshairSettings"); Thread.Sleep(300);
      RECT m = prim.Value.mon, r; GetWindowRect(ov, out r);
      Check("first launch (no settings file) centres on the Windows primary display", IsWindowVisible(ov) && Centred(ov, m, out d), S(r) + " on " + S(m));
      Check("marker scales with the primary display's DPI", Math.Abs((r.R - r.L) - 24 * Dpi(prim.Key) / 96.0) <= 1, (r.R - r.L) + " px at " + Dpi(prim.Key) + " DPI");
      Send(dlg, 0x10, 0, 0); Thread.Sleep(200);
      bool closed = FindWindow("SBCrosshairSettings", null) == IntPtr.Zero;
      var q = Start(exe, "WinSta0\\" + name, 1);
      Check("second copy exits and reopens the first copy's settings", closed && q.WaitForExit(3000) && q.ExitCode == 0 && WaitFor("SBCrosshairSettings") != IntPtr.Zero && !p.HasExited, null);
      dlg = WaitFor("SBCrosshairSettings"); Thread.Sleep(400); RECT r2; GetWindowRect(ov, out r2);
      Check("overlay stays put when settings activates", r.L == r2.L && r.T == r2.T && r.R == r2.R, null);
      FakeHover(dlg); double cpu = Cpu(p, 1500); double idle = Cpu(p, 3000);
      Check("animation runs, then stops by itself", cpu > 0 && idle == 0, cpu + " ms CPU while fading, then " + idle + " ms in 3 s");
      FakeHover(dlg); ShowWindow(dlg, 7); Pump(60); idle = Cpu(p, 3000);
      Check("minimising stops the animation at once", idle == 0, idle + " ms CPU in 3 s"); ShowWindow(dlg, 4); Pump(300);
      uint[] gdi = new uint[4], usr = new uint[4];
      for (int k = 0; k < 4; k++) {
        for (int i = 0; i < 1500; i++) { Slide(dlg, 140, 20 + i % 80); if (i % 10 == 0) { Click(dlg, 120 + i / 10 % 5); FakeHover(dlg); } }
        Thread.Sleep(1500); gdi[k] = GetGuiResources(p.Handle, 0); usr[k] = GetGuiResources(p.Handle, 1);
      }
      Check("GDI and USER handles do not grow over 6000 changes", gdi[2] <= gdi[0] + 1 && gdi[3] <= gdi[1] + 1 && usr[2] <= usr[0] + 1 && usr[3] <= usr[1] + 1, "GDI " + string.Join(",", gdi) + "; USER " + string.Join(",", usr));
      Click(dlg, 162); GetWindowRect(ov, out r2); bool other = Monitors().Count > 1 && !Centred(ov, m, out d);
      if (Monitors().Count > 1) Check("display button moves the marker to the next display", other, S(r2));
      Slide(dlg, 140, 90); Click(dlg, 122); Click(dlg, 113); Click(dlg, 163); GetWindowRect(ov, out r2);
      Check("reset restores default appearance and the primary display", r.L == r2.L && r.T == r2.T && r.R == r2.R, S(r2)); Thread.Sleep(700);
      string ini = File.ReadAllText(Ini(exe));
      Check("reset is persisted", ini.Contains("Style=0\r") && ini.Contains("Size=24\r") && ini.Contains("Color=4599295\r") && ini.Contains("Display=\r"), null);
      Click(dlg, 164); Check("quits cleanly", p.WaitForExit(3000) && p.ExitCode == 0, null);

      File.WriteAllText(Ini(exe), "[Crosshair]\r\nStyle=77\r\nSize=999999\r\nThickness=-4\r\nOpacity=abc\r\nDisplay=\\\\.\\DISPLAY99\r\nWindowX=-99999\r\nWindowY=5\r\ngarbage\0\r\n");
      p = Start(exe, "WinSta0\\" + name, 1); ov = WaitFor("SBCrosshairOverlay"); dlg = WaitFor("SBCrosshairSettings"); Thread.Sleep(200);
      GetWindowRect(ov, out r); GetWindowRect(dlg, out r2);
      Check("corrupt settings are clamped; missing display falls back to primary", Centred(ov, m, out d) && r.R - r.L <= 120 * Dpi(prim.Key) / 96 + 1 && r2.L >= m.L && r2.R <= m.R, d);
      File.SetAttributes(Ini(exe), FileAttributes.ReadOnly);
      Click(dlg, 112); Thread.Sleep(700);
      Check("unwritable settings file does not crash the app", !p.HasExited && Centred(ov, m, out d), null);
      File.SetAttributes(Ini(exe), FileAttributes.Normal);
      Click(dlg, 164); Check("quits cleanly after a save failure", p.WaitForExit(3000) && p.ExitCode == 0, null);
    } finally { if (!p.HasExited) p.Kill(); }
  }
}
