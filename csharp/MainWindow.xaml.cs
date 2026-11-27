using System.ComponentModel;
using System.Linq;
using System.Windows;
using System.Windows.Input;

namespace ResolutionSwitcher;

public partial class MainWindow : Window
{
    private sealed class PresetRow
    {
        public Preset Preset { get; init; } = null!;
        public string Name => Preset.Name;
        public string Display { get; init; } = "";
        public string Resolution => $"{Preset.Width} × {Preset.Height}";
        public string Refresh => $"{Preset.RefreshRate} Hz";
        public string Rotation => $"{Preset.Rotation}°";
        public string Hotkey => HotkeyHelper.Format(Preset.HotkeyModifiers, Preset.HotkeyKey);
    }

    public MainWindow()
    {
        InitializeComponent();
        RunAtStartupBox.IsChecked = App.Settings.RunAtStartup;
        StartMinimizedBox.IsChecked = App.Settings.StartMinimized;
        RefreshList();
    }

    public void RefreshList()
    {
        var connected = DisplayManager.GetDisplays().Select(d => d.Key).ToHashSet();
        string? selectedId = (PresetList.SelectedItem as PresetRow)?.Preset.Id;

        var rows = App.Settings.Presets.Select(p => new PresetRow
        {
            Preset = p,
            Display = p.DisplayName + (connected.Contains(p.DisplayKey) ? "" : " (disconnected)")
        }).ToList();

        PresetList.ItemsSource = rows;
        PresetList.SelectedItem = rows.FirstOrDefault(r => r.Preset.Id == selectedId);
    }

    private Preset? Selected => (PresetList.SelectedItem as PresetRow)?.Preset;

    private void Add_Click(object sender, RoutedEventArgs e)
    {
        var dlg = new PresetEditorWindow(null) { Owner = this };
        if (dlg.ShowDialog() == true && dlg.Result != null)
        {
            App.Settings.Presets.Add(dlg.Result);
            App.Instance.SettingsChanged();
            RefreshList();
        }
    }

    private void Edit_Click(object sender, RoutedEventArgs e) => EditSelected();

    private void PresetList_MouseDoubleClick(object sender, MouseButtonEventArgs e)
    {
        if (Selected != null) EditSelected();
    }

    private void EditSelected()
    {
        var preset = Selected;
        if (preset == null) return;
        var dlg = new PresetEditorWindow(preset) { Owner = this };
        if (dlg.ShowDialog() == true && dlg.Result != null)
        {
            int index = App.Settings.Presets.FindIndex(p => p.Id == preset.Id);
            if (index >= 0) App.Settings.Presets[index] = dlg.Result;
            App.Instance.SettingsChanged();
            RefreshList();
        }
    }

    private void Delete_Click(object sender, RoutedEventArgs e)
    {
        var preset = Selected;
        if (preset == null) return;
        if (MessageBox.Show(this, $"Delete preset \"{preset.Name}\"?", "Resolution Switcher",
                            MessageBoxButton.YesNo, MessageBoxImage.Question) != MessageBoxResult.Yes) return;
        App.Settings.Presets.RemoveAll(p => p.Id == preset.Id);
        App.Instance.SettingsChanged();
        RefreshList();
    }

    private void Apply_Click(object sender, RoutedEventArgs e)
    {
        var preset = Selected;
        if (preset == null) return;
        string? error = DisplayManager.Apply(preset);
        if (error != null)
            MessageBox.Show(this, error, "Resolution Switcher", MessageBoxButton.OK, MessageBoxImage.Warning);
    }

    private void RunAtStartupBox_Click(object sender, RoutedEventArgs e)
    {
        App.Settings.RunAtStartup = RunAtStartupBox.IsChecked == true;
        App.Instance.SettingsChanged();
    }

    private void StartMinimizedBox_Click(object sender, RoutedEventArgs e)
    {
        App.Settings.StartMinimized = StartMinimizedBox.IsChecked == true;
        App.Instance.SettingsChanged();
    }

    protected override void OnClosing(CancelEventArgs e)
    {
        if (!App.Exiting)
        {
            e.Cancel = true;   // keep running in the tray
            Hide();
        }
        base.OnClosing(e);
    }
}
