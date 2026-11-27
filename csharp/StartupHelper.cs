using System;
using Microsoft.Win32;

namespace ResolutionSwitcher;

public static class StartupHelper
{
    private const string RunKey = @"Software\Microsoft\Windows\CurrentVersion\Run";
    private const string ValueName = "ResolutionSwitcher";

    public static void Set(bool enable)
    {
        using var key = Registry.CurrentUser.OpenSubKey(RunKey, writable: true);
        if (key == null) return;
        if (enable)
            key.SetValue(ValueName, $"\"{Environment.ProcessPath}\" --startup");
        else
            key.DeleteValue(ValueName, throwOnMissingValue: false);
    }
}
