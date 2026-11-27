using System;
using System.Linq;
using System.Threading;
using System.Windows;
using Microsoft.Win32;
using Drawing = System.Drawing;
using Forms = System.Windows.Forms;

namespace ResolutionSwitcher;

public partial class App : Application
{
    public static AppSettings Settings { get; private set; } = new();
    public static bool Exiting { get; private set; }
    public static App Instance => (App)Current;

    private Mutex? _mutex;
    private Forms.NotifyIcon? _tray;
    private HotkeyManager? _hotkeys;
    private MainWindow? _window;
    private Drawing.Icon? _icon;

    protected override void OnStartup(StartupEventArgs e)
    {
        base.OnStartup(e);

        _mutex = new Mutex(true, @"Local\ResolutionSwitcherSingleInstance", out bool createdNew);
        if (!createdNew)
        {
            MessageBox.Show("Resolution Switcher is already running (see the system tray).",
                            "Resolution Switcher", MessageBoxButton.OK, MessageBoxImage.Information);
            Shutdown();
            return;
        }

        Settings = SettingsStore.Load();
        if (!Settings.Initialized)
        {
            CreateDefaultPresets();   // first run: current mode of every display
            Settings.Initialized = true;
            SettingsStore.Save(Settings);
        }
        StartupHelper.Set(Settings.RunAtStartup);

        _icon = CreateIcon();
        _tray = new Forms.NotifyIcon { Icon = _icon, Text = "Resolution Switcher", Visible = true };
        var menu = new Forms.ContextMenuStrip();
        menu.Opening += (_, _) => BuildMenu(menu);
        _tray.ContextMenuStrip = menu;
        _tray.MouseClick += (_, args) =>
        {
            if (args.Button == Forms.MouseButtons.Left) ShowSettings();
        };

        _hotkeys = new HotkeyManager();
        _hotkeys.HotkeyPressed += id =>
        {
            var preset = Settings.Presets.FirstOrDefault(p => p.Id == id);
            if (preset != null) ApplyPreset(preset);
        };
        RegisterHotkeys();

        SystemEvents.DisplaySettingsChanged += (_, _) =>
            Dispatcher.BeginInvoke(new Action(() => _window?.RefreshList()));

        bool fromStartup = e.Args.Contains("--startup");
        if (!(fromStartup && Settings.StartMinimized)) ShowSettings();
    }

    /// <summary>Call after Settings were modified: saves, re-registers hotkeys, updates autostart.</summary>
    public void SettingsChanged()
    {
        SettingsStore.Save(Settings);
        StartupHelper.Set(Settings.RunAtStartup);
        RegisterHotkeys();
    }

    public void ApplyPreset(Preset preset)
    {
        string? error = DisplayManager.Apply(preset);
        if (error != null)
            _tray?.ShowBalloonTip(4000, "Resolution Switcher", $"{preset.Name}: {error}", Forms.ToolTipIcon.Warning);
    }

    private void RegisterHotkeys()
    {
        if (_hotkeys == null) return;
        var failed = _hotkeys.RegisterAll(Settings.Presets);
        if (failed.Count > 0)
            _tray?.ShowBalloonTip(5000, "Resolution Switcher",
                "Could not register hotkey (used by another program?):\n" + string.Join("\n", failed),
                Forms.ToolTipIcon.Warning);
    }

    private static void CreateDefaultPresets()
    {
        foreach (var d in DisplayManager.GetDisplays())
        {
            var m = DisplayManager.GetCurrentMode(d.DeviceName);
            if (m == null) continue;
            Settings.Presets.Add(new Preset
            {
                Name = $"Default - Display {d.Number}",
                DisplayKey = d.Key,
                DisplayName = d.Name,
                Width = m.Width,
                Height = m.Height,
                RefreshRate = m.Hz,
                Rotation = m.Rotation
            });
        }
    }

    private void BuildMenu(Forms.ContextMenuStrip menu)
    {
        menu.Items.Clear();
        foreach (var d in DisplayManager.GetDisplays())
        {
            menu.Items.Add(new Forms.ToolStripMenuItem(d.Name) { Enabled = false });
            var cur = DisplayManager.GetCurrentMode(d.DeviceName);
            var presets = Settings.Presets.Where(p => p.DisplayKey == d.Key).ToList();
            if (presets.Count == 0)
                menu.Items.Add(new Forms.ToolStripMenuItem("(no presets)") { Enabled = false });

            foreach (var p in presets)
            {
                var item = new Forms.ToolStripMenuItem(
                    $"{p.Name}  ({p.Width}×{p.Height} @ {p.RefreshRate} Hz, {p.Rotation}°)")
                {
                    Checked = cur != null && cur.Width == p.Width && cur.Height == p.Height &&
                              cur.Hz == p.RefreshRate && cur.Rotation == p.Rotation,
                    ShortcutKeyDisplayString = HotkeyHelper.Format(p.HotkeyModifiers, p.HotkeyKey)
                };
                var captured = p;
                item.Click += (_, _) => ApplyPreset(captured);
                menu.Items.Add(item);
            }
            menu.Items.Add(new Forms.ToolStripSeparator());
        }
        menu.Items.Add("Settings…", null, (_, _) => ShowSettings());
        menu.Items.Add("Exit", null, (_, _) => Quit());
    }

    public void ShowSettings()
    {
        _window ??= new MainWindow();
        _window.RefreshList();
        _window.Show();
        if (_window.WindowState == WindowState.Minimized) _window.WindowState = WindowState.Normal;
        _window.Activate();
    }

    private void Quit()
    {
        Exiting = true;
        if (_tray != null)
        {
            _tray.Visible = false;
            _tray.Dispose();
        }
        _hotkeys?.Dispose();
        _window?.Close();
        _icon?.Dispose();
        Shutdown();
    }

    protected override void OnExit(ExitEventArgs e)
    {
        _mutex?.Dispose();
        base.OnExit(e);
    }

    private static Drawing.Icon CreateIcon()
    {
        using var bmp = new Drawing.Bitmap(32, 32);
        using (var g = Drawing.Graphics.FromImage(bmp))
        {
            g.Clear(Drawing.Color.Transparent);
            using var blue = new Drawing.SolidBrush(Drawing.Color.FromArgb(0, 120, 215));
            using var light = new Drawing.SolidBrush(Drawing.Color.FromArgb(210, 235, 255));
            g.FillRectangle(blue, 2, 4, 28, 18);
            g.FillRectangle(light, 5, 7, 22, 12);
            g.FillRectangle(blue, 14, 22, 4, 4);
            g.FillRectangle(blue, 9, 26, 14, 3);
        }
        IntPtr hIcon = bmp.GetHicon();
        var icon = (Drawing.Icon)Drawing.Icon.FromHandle(hIcon).Clone();
        NativeMethods.DestroyIcon(hIcon);
        return icon;
    }
}
