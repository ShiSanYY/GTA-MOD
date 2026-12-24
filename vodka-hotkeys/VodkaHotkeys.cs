using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Forms;

internal enum OneMode { Released, PassThrough, Radio, Flashlight }

internal sealed class ShortcutState
{
    internal const int One = 0x31;
    internal const int Up = 0x26;
    internal const int Tab = 0x09;
    internal const int Next = 0x51;
    internal const int PageUp = 0x49;
    internal const int PageDown = 0x4B;
    internal const int RadioHoldMilliseconds = 450;

    private readonly Action<int, bool> enqueue;
    private OneMode mode;
    private long radioStart;
    private int wheelRemainder;
    private bool leftPressed;
    private bool rightPressed;
    private bool leftCaptured;
    private bool rightCaptured;

    internal ShortcutState(Action<int, bool> enqueue)
    {
        this.enqueue = enqueue;
    }

    internal bool RadioReady(long now)
    {
        return mode == OneMode.Radio && now - radioStart >= RadioHoldMilliseconds;
    }

    internal void Reset()
    {
        mode = OneMode.Released;
        wheelRemainder = 0;
        leftPressed = false;
        rightPressed = false;
        leftCaptured = false;
        rightCaptured = false;
    }

    internal bool NumberKey(bool pressed, bool aiming, bool modified, long now)
    {
        if (!pressed)
        {
            bool consume = mode == OneMode.Flashlight;
            mode = OneMode.Released;
            wheelRemainder = 0;
            return consume;
        }
        if (mode != OneMode.Released)
            return mode == OneMode.Flashlight;
        if (modified)
        {
            mode = OneMode.PassThrough;
            return false;
        }
        if (aiming)
        {
            mode = OneMode.Flashlight;
            enqueue(Up, false);
            return true;
        }
        mode = OneMode.Radio;
        radioStart = now;
        wheelRemainder = 0;
        return false;
    }

    internal bool MouseButton(bool left, bool pressed, bool modified, long now)
    {
        if (left)
            return Station(pressed, modified, now, ref leftPressed, ref leftCaptured, Tab);
        return Station(pressed, modified, now, ref rightPressed, ref rightCaptured, Next);
    }

    private bool Station(bool pressed, bool modified, long now, ref bool keyDown, ref bool captured, int output)
    {
        if (!pressed)
        {
            bool consume = captured;
            keyDown = false;
            captured = false;
            return consume;
        }
        if (keyDown)
            return captured;

        keyDown = true;
        captured = !modified && RadioReady(now);
        if (captured)
            enqueue(output, true);
        return captured;
    }

    internal bool Scroll(int delta, bool modified, long now)
    {
        if (!RadioReady(now) || modified)
            return false;
        if (wheelRemainder != 0 && Math.Sign(wheelRemainder) != Math.Sign(delta))
            wheelRemainder = 0;
        int count = wheelRemainder + delta;
        wheelRemainder = count % 120;
        for (int i = 0; i < Math.Min(4, Math.Abs(count / 120)); i++)
            enqueue(count > 0 ? PageUp : PageDown, true);
        return true;
    }
}

internal sealed class PortableHotkeys : ApplicationContext
{
    private static readonly string TargetExe =
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile),
                     @"Downloads\vodka-win64\vodka.exe");

    private struct Pulse
    {
        internal readonly int Key;
        internal readonly bool RadioOnly;
        internal Pulse(int key, bool radioOnly) { Key = key; RadioOnly = radioOnly; }
    }

    private readonly Stopwatch clock = Stopwatch.StartNew();
    private readonly Queue<Pulse> queue = new Queue<Pulse>();
    private readonly ShortcutState state;
    private readonly Queue<string> diagnostics = new Queue<string>();
    private readonly string diagnosticsPath;
    private readonly Native.HookProc keyboardCallback;
    private readonly Native.HookProc mouseCallback;
    private readonly System.Windows.Forms.Timer timer;
    private readonly NotifyIcon icon;
    private IntPtr keyHook;
    private IntPtr mouseHook;
    private IntPtr observedWindow;
    private IntPtr targetWindow;
    private uint observedProcess;
    private bool observedIsTarget;
    private int activeKey;
    private bool activeRadio;
    private long releaseAt;
    private long nextPulseAt;
    private long nextTraceAt;
    private bool checkedPulse;

    internal PortableHotkeys(string diagnosticsPath)
    {
        this.diagnosticsPath = diagnosticsPath;
        state = new ShortcutState(Enqueue);
        keyboardCallback = OnKeyboard;
        mouseCallback = OnMouse;
        Native.Install(keyboardCallback, mouseCallback, out keyHook, out mouseHook);
        var menu = new ContextMenuStrip();
        menu.Items.Add("退出 VODKA 改键", null, delegate { ExitThread(); });
        icon = new NotifyIcon
        {
            Icon = SystemIcons.Application,
            Text = "VODKA 改键：按住 1 时滚轮翻页，鼠标左右键换台",
            ContextMenuStrip = menu,
            Visible = true
        };
        timer = new System.Windows.Forms.Timer { Interval = 15 };
        timer.Tick += delegate { Tick(); };
        timer.Start();
    }

    private static bool Modified()
    {
        return Native.Held(0x10) || Native.Held(0x11) || Native.Held(0x12)
            || Native.Held(0x5B) || Native.Held(0x5C);
    }

    private void Enqueue(int key, bool radioOnly)
    {
        if (queue.Count < 8)
        {
            queue.Enqueue(new Pulse(key, radioOnly));
            Trace("queued " + (Keys)key);
        }
    }

    private void Trace(string message)
    {
        if (diagnosticsPath != null && diagnostics.Count < 64)
            diagnostics.Enqueue(DateTime.Now.ToString("HH:mm:ss.fff") + " " + message);
    }

    private void FlushDiagnostics(long now)
    {
        if (diagnostics.Count == 0 || now < nextTraceAt)
            return;
        nextTraceAt = now + 300;
        try { File.AppendAllLines(diagnosticsPath, diagnostics); }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
        diagnostics.Clear();
    }

    private bool GameForeground()
    {
        return targetWindow != IntPtr.Zero && Native.GetForegroundWindow() == targetWindow;
    }

    private IntPtr OnKeyboard(int code, IntPtr message, IntPtr data)
    {
        if (code == 0 && Marshal.ReadIntPtr(data, 16) != Native.ExtraInfo && GameForeground())
        {
            int key = Marshal.ReadInt32(data, 0);
            if (key == ShortcutState.One)
            {
                int flags = Marshal.ReadInt32(data, 8);
                bool pressed = (flags & 0x80) == 0;
                long now = clock.ElapsedMilliseconds;
                bool wasRadio = state.RadioReady(now);
                bool handled = state.NumberKey(pressed, Native.Held(0x02), Modified(), now);
                if (!pressed || handled || !wasRadio)
                    Trace("1" + (pressed ? " down" : " up") + (handled ? " handled" : " passthrough"));
                if (handled)
                    return new IntPtr(1);
            }
        }
        return Native.CallNextHookEx(IntPtr.Zero, code, message, data);
    }

    private IntPtr OnMouse(int code, IntPtr message, IntPtr data)
    {
        if (code == 0 && GameForeground())
        {
            long kind = message.ToInt64();
            long now = clock.ElapsedMilliseconds;
            if (kind == 0x020A)
            {
                int delta = (short)(Marshal.ReadInt32(data, 8) >> 16);
                if (state.Scroll(delta, Modified(), now))
                    return new IntPtr(1);
            }
            else if (kind == 0x0201 || kind == 0x0202 || kind == 0x0204 || kind == 0x0205)
            {
                bool left = kind == 0x0201 || kind == 0x0202;
                bool pressed = kind == 0x0201 || kind == 0x0204;
                if (state.MouseButton(left, pressed, Modified(), now))
                {
                    Trace((left ? "left mouse" : "right mouse") + (pressed ? " down" : " up") + " handled");
                    return new IntPtr(1);
                }
            }
        }
        return Native.CallNextHookEx(IntPtr.Zero, code, message, data);
    }

    private void UpdateForeground()
    {
        IntPtr foreground = Native.GetForegroundWindow();
        if (foreground == observedWindow)
            return;

        observedWindow = foreground;
        uint pid = 0;
        if (foreground != IntPtr.Zero)
            Native.GetWindowThreadProcessId(foreground, out pid);
        if (pid != observedProcess)
        {
            observedProcess = pid;
            observedIsTarget = pid != 0 && MatchesGame(pid);
        }
        targetWindow = observedIsTarget ? foreground : IntPtr.Zero;
        if (targetWindow != IntPtr.Zero)
            Trace("VODKA foreground");
        state.Reset();
        queue.Clear();
        ReleaseActive();
    }

    private static bool MatchesGame(uint pid)
    {
        try
        {
            using (Process process = Process.GetProcessById((int)pid))
            {
                return process.ProcessName.Equals("vodka", StringComparison.OrdinalIgnoreCase)
                    && string.Equals(process.MainModule.FileName, TargetExe, StringComparison.OrdinalIgnoreCase);
            }
        }
        catch (ArgumentException) { return false; }
        catch (InvalidOperationException) { return false; }
        catch (System.ComponentModel.Win32Exception) { return false; }
    }

    private void Tick()
    {
        UpdateForeground();
        long now = clock.ElapsedMilliseconds;
        FlushDiagnostics(now);
        bool radio = state.RadioReady(now);
        if (activeKey != 0 && diagnosticsPath != null && !checkedPulse && now >= releaseAt - 95)
        {
            Trace((Keys)activeKey + (Native.Held(activeKey) ? " visible to key polling" : " not visible to key polling"));
            checkedPulse = true;
        }
        if (activeKey != 0 && (now >= releaseAt || (activeRadio && !radio)))
        {
            ReleaseActive();
            nextPulseAt = now + 35;
        }

        if (!GameForeground() || activeKey != 0 || now < nextPulseAt || Modified())
            return;
        while (queue.Count > 0)
        {
            Pulse pulse = queue.Dequeue();
            if ((pulse.RadioOnly && !radio) || (!pulse.RadioOnly && !Native.Held(0x02))
                || Native.Held(pulse.Key))
                continue;
            if (!GameForeground())
                return;
            if (Native.SendKey(pulse.Key, false))
            {
                activeKey = pulse.Key;
                activeRadio = pulse.RadioOnly;
                releaseAt = now + 130;
                checkedPulse = false;
                Trace("pressed " + (Keys)pulse.Key);
            }
            else
                Trace("Windows rejected input for " + (Keys)pulse.Key);
            return;
        }
    }

    private void ReleaseActive()
    {
        if (activeKey != 0)
        {
            Native.SendKey(activeKey, true);
            activeKey = 0;
        }
    }

    protected override void ExitThreadCore()
    {
        timer.Stop();
        ReleaseActive();
        FlushDiagnostics(long.MaxValue - 300);
        Native.UnhookWindowsHookEx(keyHook);
        Native.UnhookWindowsHookEx(mouseHook);
        icon.Visible = false;
        icon.ContextMenuStrip.Dispose();
        icon.Dispose();
        timer.Dispose();
        base.ExitThreadCore();
    }

    [STAThread]
    private static int Main(string[] args)
    {
        try
        {
            if (args.Length == 1 && args[0] == "--self-test")
                return VerifyLogic() ? 0 : 1;
            if (args.Length == 1 && args[0] == "--check-hooks")
            {
                Native.HookProc forward = delegate(int code, IntPtr message, IntPtr value)
                { return Native.CallNextHookEx(IntPtr.Zero, code, message, value); };
                IntPtr keys, mouse;
                Native.Install(forward, forward, out keys, out mouse);
                bool keyboardRemoved = Native.UnhookWindowsHookEx(keys);
                bool mouseRemoved = Native.UnhookWindowsHookEx(mouse);
                GC.KeepAlive(forward);
                return keyboardRemoved && mouseRemoved ? 0 : 1;
            }
            using (var mutex = new Mutex(false, @"Local\VODKA-Portable-Hotkeys"))
            {
                try { if (!mutex.WaitOne(0)) return 0; }
                catch (AbandonedMutexException) { }
                try
                {
                    Application.EnableVisualStyles();
                    string tracePath = args.Length == 1 && args[0] == "--diagnostic"
                        ? Path.Combine(Path.GetTempPath(), "vodka-hotkeys-radio-trace.log") : null;
                    Application.Run(new PortableHotkeys(tracePath));
                }
                finally { mutex.ReleaseMutex(); }
            }
            return 0;
        }
        catch (Exception ex)
        {
            if (args.Length == 0)
                MessageBox.Show(ex.Message, "VODKA 改键未启动", MessageBoxButtons.OK, MessageBoxIcon.Error);
            return 1;
        }
    }

    private static bool VerifyLogic()
    {
        var generated = new List<string>();
        var test = new ShortcutState(delegate(int key, bool radio) { generated.Add(key + ":" + radio); });
        if (test.Scroll(120, false, 0) || test.MouseButton(true, true, false, 1))
            return false;
        if (test.NumberKey(true, false, false, 10) || test.Scroll(120, false, 300))
            return false;
        if (!test.Scroll(60, false, 600) || !test.Scroll(60, false, 650) || !test.Scroll(-120, false, 700))
            return false;
        if (test.MouseButton(true, true, false, 680)
            || test.MouseButton(true, false, false, 705))
            return false;
        if (!test.MouseButton(true, true, false, 710)
            || !test.MouseButton(true, true, false, 730)
            || !test.MouseButton(true, false, false, 750)
            || !test.MouseButton(false, true, false, 800)
            || !test.MouseButton(false, false, false, 850))
            return false;
        if (test.NumberKey(false, false, false, 900) || test.Scroll(120, false, 910))
            return false;
        if (!test.NumberKey(true, true, false, 930)
            || !test.NumberKey(true, true, false, 940)
            || test.RadioReady(1500)
            || !test.NumberKey(false, false, false, 1600))
            return false;
        if (test.NumberKey(true, true, true, 1710)
            || test.NumberKey(true, true, false, 1715)
            || test.NumberKey(false, false, false, 1720))
            return false;
        test.NumberKey(true, false, false, 1800);
        test.Reset();
        if (test.Scroll(120, false, 2600)) return false;
        return string.Join(",", generated) == "73:True,75:True,9:True,81:True,38:False"
            && Native.InputSize == (IntPtr.Size == 8 ? 40 : 28)
            && Native.KeyFlags(ShortcutState.Up, 0x0048, false) == 9
            && Native.KeyFlags(ShortcutState.Up, 0xE048, true) == 11
            && Native.KeyFlags(ShortcutState.Next, 0x0010, false) == 8;
    }
}

internal static class Native
{
    internal delegate IntPtr HookProc(int code, IntPtr message, IntPtr data);

    [DllImport("user32.dll")] internal static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] internal static extern uint GetWindowThreadProcessId(IntPtr window, out uint pid);
    [DllImport("user32.dll")] private static extern short GetAsyncKeyState(int key);
    [DllImport("user32.dll", SetLastError = true)] private static extern IntPtr SetWindowsHookExW(int type, HookProc function, IntPtr module, uint thread);
    [DllImport("user32.dll", SetLastError = true)] internal static extern bool UnhookWindowsHookEx(IntPtr hook);
    [DllImport("user32.dll")] internal static extern IntPtr CallNextHookEx(IntPtr hook, int code, IntPtr message, IntPtr data);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] private static extern IntPtr GetModuleHandle(string name);
    [DllImport("user32.dll", SetLastError = true)] private static extern uint SendInput(uint count, Input[] input, int size);
    [DllImport("user32.dll")] private static extern uint MapVirtualKeyW(uint key, uint type);

    [StructLayout(LayoutKind.Sequential)]
    private struct KeyboardInput
    {
        internal ushort Key, Scan;
        internal uint Flags, Time;
        internal UIntPtr Extra;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct MouseInput
    {
        internal int X, Y;
        internal uint Data, Flags, Time;
        internal UIntPtr Extra;
    }

    [StructLayout(LayoutKind.Explicit)]
    private struct InputData
    {
        [FieldOffset(0)] internal KeyboardInput Keyboard;
        [FieldOffset(0)] internal MouseInput Mouse;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct Input
    {
        internal uint Type;
        internal InputData Data;
    }

    internal static readonly int InputSize = Marshal.SizeOf(typeof(Input));
    internal static readonly IntPtr ExtraInfo = new IntPtr(0x564F444B);

    internal static bool Held(int key) { return GetAsyncKeyState(key) < 0; }

    internal static void Install(HookProc keyboard, HookProc mouse, out IntPtr keys, out IntPtr mouseHook)
    {
        IntPtr module = GetModuleHandle(null);
        keys = SetWindowsHookExW(13, keyboard, module, 0);
        if (keys == IntPtr.Zero) throw new System.ComponentModel.Win32Exception();
        mouseHook = SetWindowsHookExW(14, mouse, module, 0);
        if (mouseHook == IntPtr.Zero)
        {
            int error = Marshal.GetLastWin32Error();
            UnhookWindowsHookEx(keys);
            throw new System.ComponentModel.Win32Exception(error);
        }
    }

    internal static uint KeyFlags(int key, uint scan, bool release)
    {
        // The standalone Up arrow needs E0 even on layouts where MapVirtualKey
        // returns plain 0x48, which would otherwise send the keypad key.
        bool extended = key == ShortcutState.Up || (scan & 0xFF00) == 0xE000;
        return 8u | (extended ? 1u : 0u) | (release ? 2u : 0u);
    }

    internal static bool SendKey(int key, bool release)
    {
        var input = new Input { Type = 1 };
        uint scan = MapVirtualKeyW((uint)key, 4);
        if (scan == 0)
            return false;
        input.Data.Keyboard.Scan = (ushort)(scan & 0xFF);
        input.Data.Keyboard.Flags = KeyFlags(key, scan, release);
        input.Data.Keyboard.Extra = new UIntPtr((ulong)ExtraInfo.ToInt64());
        return SendInput(1, new[] { input }, InputSize) == 1;
    }
}
