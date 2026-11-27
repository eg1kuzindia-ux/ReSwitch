using System;
using System.Collections.Generic;
using System.Linq;
using static ResolutionSwitcher.NativeMethods;

namespace ResolutionSwitcher;

/// <summary>Enumerates displays/modes and applies presets. Sizes are always "landscape" (not swapped by rotation).</summary>
public static class DisplayManager
{
    public static List<DisplayInfo> GetDisplays()
    {
        var result = new List<DisplayInfo>();
        for (uint i = 0; ; i++)
        {
            var dd = DISPLAY_DEVICE.Create();
            if (!EnumDisplayDevices(null, i, ref dd, 0)) break;
            if ((dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) == 0) continue;
            if ((dd.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER) != 0) continue;

            string key = dd.DeviceName;
            string desc = dd.DeviceString;
            var mon = DISPLAY_DEVICE.Create();
            if (EnumDisplayDevices(dd.DeviceName, 0, ref mon, 0))
            {
                key = mon.DeviceID;
                desc = mon.DeviceString;
            }

            string digits = new string(dd.DeviceName.Reverse().TakeWhile(char.IsDigit).Reverse().ToArray());
            int.TryParse(digits, out int number);
            bool primary = (dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0;
            string name = $"Display {number} - {desc}" + (primary ? " (primary)" : "");
            result.Add(new DisplayInfo(dd.DeviceName, key, name, number, primary));
        }
        return result;
    }

    public static DisplayMode? GetCurrentMode(string device)
    {
        var dm = DEVMODE.Create();
        if (!EnumDisplaySettings(device, ENUM_CURRENT_SETTINGS, ref dm)) return null;
        int rot = (int)dm.dmDisplayOrientation * 90;
        int w = (int)dm.dmPelsWidth, h = (int)dm.dmPelsHeight;
        if (rot is 90 or 270) (w, h) = (h, w);
        return new DisplayMode(w, h, (int)dm.dmDisplayFrequency, rot);
    }

    public static List<DisplayMode> GetModes(string device)
    {
        var modes = new List<DisplayMode>();
        int rot = GetCurrentMode(device)?.Rotation ?? 0;
        bool swap = rot is 90 or 270;

        for (int i = 0; ; i++)
        {
            var dm = DEVMODE.Create();
            if (!EnumDisplaySettings(device, i, ref dm)) break;
            if (dm.dmBitsPerPel < 32) continue;
            if ((dm.dmDisplayFlags & 0x2) != 0) continue;   // DM_INTERLACED
            if (dm.dmDisplayFrequency <= 1) continue;       // "hardware default"

            int w = (int)dm.dmPelsWidth, h = (int)dm.dmPelsHeight;
            if (swap) (w, h) = (h, w);
            var mode = new DisplayMode(w, h, (int)dm.dmDisplayFrequency, rot);
            if (!modes.Contains(mode)) modes.Add(mode);
        }
        return modes;
    }

    /// <summary>Applies a preset. Returns null on success, otherwise an error message.</summary>
    public static string? Apply(Preset p)
    {
        var display = GetDisplays().FirstOrDefault(d => d.Key == p.DisplayKey);
        if (display == null) return "The display for this preset is not connected.";

        var dm = DEVMODE.Create();
        if (!EnumDisplaySettings(display.DeviceName, ENUM_CURRENT_SETTINGS, ref dm))
            return "Cannot read the current display settings.";

        bool swap = p.Rotation is 90 or 270;
        dm.dmPelsWidth = (uint)(swap ? p.Height : p.Width);
        dm.dmPelsHeight = (uint)(swap ? p.Width : p.Height);
        dm.dmDisplayFrequency = (uint)p.RefreshRate;
        dm.dmDisplayOrientation = (uint)(p.Rotation / 90);   // 0,1,2,3 = 0,90,180,270
        dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY |
                      DM_DISPLAYORIENTATION | DM_POSITION | DM_BITSPERPEL;

        int r = ChangeDisplaySettingsEx(display.DeviceName, ref dm, IntPtr.Zero, CDS_TEST, IntPtr.Zero);
        if (r != DISP_CHANGE_SUCCESSFUL) return Describe(r);

        r = ChangeDisplaySettingsEx(display.DeviceName, ref dm, IntPtr.Zero, CDS_UPDATEREGISTRY, IntPtr.Zero);
        return r == DISP_CHANGE_SUCCESSFUL ? null : Describe(r);
    }

    private static string Describe(int r) => r switch
    {
        DISP_CHANGE_BADMODE => "This mode is not supported by the display.",
        DISP_CHANGE_RESTART => "A restart is required to apply this mode.",
        DISP_CHANGE_BADFLAGS => "Invalid flags.",
        DISP_CHANGE_BADPARAM => "Invalid parameter.",
        DISP_CHANGE_BADDUALVIEW => "Not supported in the current DualView configuration.",
        DISP_CHANGE_NOTUPDATED => "Could not save the settings to the registry.",
        _ => "The display driver failed to apply the mode."
    };
}
