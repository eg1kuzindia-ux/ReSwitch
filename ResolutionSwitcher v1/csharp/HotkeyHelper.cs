using System.Collections.Generic;
using System.Windows.Input;

namespace ResolutionSwitcher;

public static class HotkeyHelper
{
    public static string Format(uint mods, uint vk)
    {
        if (vk == 0) return "";
        var parts = new List<string>();
        if ((mods & 2) != 0) parts.Add("Ctrl");
        if ((mods & 1) != 0) parts.Add("Alt");
        if ((mods & 4) != 0) parts.Add("Shift");
        if ((mods & 8) != 0) parts.Add("Win");

        string name = KeyInterop.KeyFromVirtualKey((int)vk).ToString();
        if (name.Length == 2 && name[0] == 'D' && char.IsDigit(name[1])) name = name[1].ToString();
        parts.Add(name);
        return string.Join("+", parts);
    }
}
