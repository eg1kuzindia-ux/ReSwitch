using System;
using System.Collections.Generic;
using System.Windows.Interop;
using static ResolutionSwitcher.NativeMethods;

namespace ResolutionSwitcher;

/// <summary>Global hotkeys through a message-only window.</summary>
public sealed class HotkeyManager : IDisposable
{
    private const int WM_HOTKEY = 0x0312;
    private const uint MOD_NOREPEAT = 0x4000;

    private readonly HwndSource _source;
    private readonly Dictionary<int, string> _ids = new();
    private int _next = 1;

    public event Action<string>? HotkeyPressed;   // preset id

    public HotkeyManager()
    {
        var p = new HwndSourceParameters("ResolutionSwitcherHotkeys")
        {
            Width = 0,
            Height = 0,
            ParentWindow = new IntPtr(-3)   // HWND_MESSAGE
        };
        _source = new HwndSource(p);
        _source.AddHook(WndProc);
    }

    /// <summary>Registers all preset hotkeys. Returns descriptions of the ones that failed.</summary>
    public List<string> RegisterAll(IEnumerable<Preset> presets)
    {
        UnregisterAll();
        var failed = new List<string>();
        foreach (var p in presets)
        {
            if (p.HotkeyKey == 0) continue;
            int id = _next++;
            if (RegisterHotKey(_source.Handle, id, p.HotkeyModifiers | MOD_NOREPEAT, p.HotkeyKey))
                _ids[id] = p.Id;
            else
                failed.Add($"{p.Name} ({HotkeyHelper.Format(p.HotkeyModifiers, p.HotkeyKey)})");
        }
        return failed;
    }

    private void UnregisterAll()
    {
        foreach (int id in _ids.Keys) UnregisterHotKey(_source.Handle, id);
        _ids.Clear();
    }

    private IntPtr WndProc(IntPtr hwnd, int msg, IntPtr wParam, IntPtr lParam, ref bool handled)
    {
        if (msg == WM_HOTKEY && _ids.TryGetValue(wParam.ToInt32(), out var presetId))
        {
            HotkeyPressed?.Invoke(presetId);
            handled = true;
        }
        return IntPtr.Zero;
    }

    public void Dispose()
    {
        UnregisterAll();
        _source.Dispose();
    }
}
