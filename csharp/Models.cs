using System;
using System.Collections.Generic;

namespace ResolutionSwitcher;

public sealed class Preset
{
    public string Id { get; set; } = Guid.NewGuid().ToString("N");
    public string Name { get; set; } = "";
    public string DisplayKey { get; set; } = "";
    public string DisplayName { get; set; } = "";
    public int Width { get; set; }          // "landscape" size, before rotation
    public int Height { get; set; }
    public int RefreshRate { get; set; }
    public int Rotation { get; set; }       // 0 / 90 / 180 / 270
    public uint HotkeyModifiers { get; set; } // MOD_ALT=1, MOD_CONTROL=2, MOD_SHIFT=4, MOD_WIN=8
    public uint HotkeyKey { get; set; }       // virtual-key code, 0 = none

    public Preset Clone() => (Preset)MemberwiseClone();
}

public sealed class AppSettings
{
    public bool Initialized { get; set; }
    public bool RunAtStartup { get; set; } = true;
    public bool StartMinimized { get; set; } = true;
    public List<Preset> Presets { get; set; } = new();
}

public sealed record DisplayInfo(string DeviceName, string Key, string Name, int Number, bool IsPrimary);

public sealed record DisplayMode(int Width, int Height, int Hz, int Rotation);
