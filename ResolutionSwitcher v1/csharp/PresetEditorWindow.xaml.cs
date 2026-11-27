using System.Collections.Generic;
using System.Linq;
using System.Windows;
using System.Windows.Input;

namespace ResolutionSwitcher;

public partial class PresetEditorWindow : Window
{
    private sealed record Res(int W, int H)
    {
        public override string ToString() => $"{W} × {H}";
    }

    private readonly Preset? _source;
    private readonly List<DisplayInfo> _displays;
    private List<DisplayMode> _modes = new();
    private DisplayMode? _cur;
    private Res? _wantRes;
    private int _wantHz;
    private uint _mods;
    private uint _vk;

    public Preset? Result { get; private set; }

    public PresetEditorWindow(Preset? existing)
    {
        InitializeComponent();
        _source = existing;
        Title = existing == null ? "Add preset" : "Edit preset";
        RotCombo.ItemsSource = new[] { 0, 90, 180, 270 };
        _displays = DisplayManager.GetDisplays();

        if (existing != null)
        {
            NameBox.Text = existing.Name;
            _wantRes = new Res(existing.Width, existing.Height);
            _wantHz = existing.RefreshRate;
            _mods = existing.HotkeyModifiers;
            _vk = existing.HotkeyKey;
        }

        DisplayCombo.ItemsSource = _displays;
        DisplayCombo.SelectedItem =
            _displays.FirstOrDefault(d => existing != null && d.Key == existing.DisplayKey)
            ?? _displays.FirstOrDefault(d => d.IsPrimary)
            ?? _displays.FirstOrDefault();

        RotCombo.SelectedItem = existing?.Rotation ?? _cur?.Rotation ?? 0;
        _wantRes = null;   // only used for the initial selection
        _wantHz = 0;
        UpdateHotkeyText();
    }

    private void DisplayCombo_SelectionChanged(object sender, System.Windows.Controls.SelectionChangedEventArgs e)
    {
        if (DisplayCombo.SelectedItem is not DisplayInfo d) return;
        _modes = DisplayManager.GetModes(d.DeviceName);
        _cur = DisplayManager.GetCurrentMode(d.DeviceName);

        var list = _modes.Select(m => new Res(m.Width, m.Height)).Distinct()
                         .OrderByDescending(r => r.W).ThenByDescending(r => r.H).ToList();
        ResCombo.ItemsSource = list;

        Res? pick = _wantRes != null && list.Contains(_wantRes) ? _wantRes : null;
        if (pick == null && _cur != null)
        {
            var c = new Res(_cur.Width, _cur.Height);
            if (list.Contains(c)) pick = c;
        }
        ResCombo.SelectedItem = pick ?? list.FirstOrDefault();
    }

    private void ResCombo_SelectionChanged(object sender, System.Windows.Controls.SelectionChangedEventArgs e)
    {
        if (ResCombo.SelectedItem is not Res r) return;
        int prefer = _wantHz != 0 ? _wantHz : (HzCombo.SelectedItem is int sel ? sel : 0);

        var rates = _modes.Where(m => m.Width == r.W && m.Height == r.H)
                          .Select(m => m.Hz).Distinct().OrderByDescending(x => x).ToList();
        HzCombo.ItemsSource = rates;

        int pick;
        if (rates.Contains(prefer)) pick = prefer;
        else if (_cur != null && _cur.Width == r.W && _cur.Height == r.H && rates.Contains(_cur.Hz)) pick = _cur.Hz;
        else pick = rates.FirstOrDefault();
        HzCombo.SelectedItem = pick;
    }

    private void HotkeyBox_PreviewKeyDown(object sender, KeyEventArgs e)
    {
        var key = e.Key switch
        {
            Key.System => e.SystemKey,
            Key.ImeProcessed => e.ImeProcessedKey,
            Key.DeadCharProcessed => e.DeadCharProcessedKey,
            _ => e.Key
        };

        if (key == Key.Tab && Keyboard.Modifiers == ModifierKeys.None) return;   // let focus move on
        e.Handled = true;

        if (key is Key.Delete or Key.Back)
        {
            _mods = 0;
            _vk = 0;
            UpdateHotkeyText();
            return;
        }
        if (key is Key.LeftCtrl or Key.RightCtrl or Key.LeftAlt or Key.RightAlt or
                   Key.LeftShift or Key.RightShift or Key.LWin or Key.RWin) return;

        var mods = Keyboard.Modifiers;
        bool isFKey = key >= Key.F1 && key <= Key.F24;
        if (mods == ModifierKeys.None && !isFKey) return;   // bare letters would block typing everywhere

        _mods = (uint)mods;   // ModifierKeys values match MOD_ALT/CONTROL/SHIFT/WIN
        _vk = (uint)KeyInterop.VirtualKeyFromKey(key);
        UpdateHotkeyText();
    }

    private void ClearHotkey_Click(object sender, RoutedEventArgs e)
    {
        _mods = 0;
        _vk = 0;
        UpdateHotkeyText();
    }

    private void UpdateHotkeyText() => HotkeyBox.Text = HotkeyHelper.Format(_mods, _vk);

    private void Ok_Click(object sender, RoutedEventArgs e)
    {
        if (DisplayCombo.SelectedItem is not DisplayInfo d ||
            ResCombo.SelectedItem is not Res r ||
            HzCombo.SelectedItem is not int hz ||
            RotCombo.SelectedItem is not int rot)
        {
            MessageBox.Show(this, "Please choose display, resolution, refresh rate and rotation.",
                            "Resolution Switcher", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }

        if (_vk != 0)
        {
            var other = App.Settings.Presets.FirstOrDefault(x =>
                x.Id != _source?.Id && x.HotkeyKey == _vk && x.HotkeyModifiers == _mods);
            if (other != null)
            {
                MessageBox.Show(this,
                    $"The hotkey {HotkeyHelper.Format(_mods, _vk)} is already used by preset \"{other.Name}\".",
                    "Resolution Switcher", MessageBoxButton.OK, MessageBoxImage.Warning);
                return;
            }
        }

        var preset = _source?.Clone() ?? new Preset();
        preset.DisplayKey = d.Key;
        preset.DisplayName = d.Name;
        preset.Width = r.W;
        preset.Height = r.H;
        preset.RefreshRate = hz;
        preset.Rotation = rot;
        preset.HotkeyModifiers = _vk == 0 ? 0 : _mods;
        preset.HotkeyKey = _vk;
        preset.Name = string.IsNullOrWhiteSpace(NameBox.Text) ? $"{r.W}x{r.H} @ {hz} Hz" : NameBox.Text.Trim();

        Result = preset;
        DialogResult = true;
    }
}
