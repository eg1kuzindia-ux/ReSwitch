#include "display.h"
#include <windows.h>
#include <algorithm>
#include <cstdlib>
#include <utility>

namespace {

bool ReadRaw(const std::wstring& dev, DWORD index, DEVMODEW& dm) {
    ZeroMemory(&dm, sizeof(dm));
    dm.dmSize = sizeof(dm);
    return EnumDisplaySettingsW(dev.c_str(), index, &dm) != FALSE;
}

int RotationOf(const DEVMODEW& dm) {
    switch (dm.dmDisplayOrientation) {
    case DMDO_90:  return 90;
    case DMDO_180: return 180;
    case DMDO_270: return 270;
    default:       return 0;
    }
}

std::wstring Describe(LONG r) {
    switch (r) {
    case DISP_CHANGE_BADMODE:     return L"This mode is not supported by the display.";
    case DISP_CHANGE_RESTART:     return L"A restart is required to apply this mode.";
    case DISP_CHANGE_BADFLAGS:    return L"Invalid flags.";
    case DISP_CHANGE_BADPARAM:    return L"Invalid parameter.";
    case DISP_CHANGE_BADDUALVIEW: return L"Not supported in the current DualView configuration.";
    case DISP_CHANGE_NOTUPDATED:  return L"Could not save the settings to the registry.";
    default:                      return L"The display driver failed to apply the mode.";
    }
}

} // namespace

std::vector<DisplayInfo> GetDisplays() {
    std::vector<DisplayInfo> result;
    DISPLAY_DEVICEW dd;
    for (DWORD i = 0;; ++i) {
        ZeroMemory(&dd, sizeof(dd));
        dd.cb = sizeof(dd);
        if (!EnumDisplayDevicesW(nullptr, i, &dd, 0)) break;
        if (!(dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) continue;
        if (dd.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER) continue;

        DisplayInfo info;
        info.deviceName = dd.DeviceName;
        info.primary = (dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0;
        info.key = dd.DeviceName;
        std::wstring desc = dd.DeviceString;

        DISPLAY_DEVICEW mon;
        ZeroMemory(&mon, sizeof(mon));
        mon.cb = sizeof(mon);
        if (EnumDisplayDevicesW(dd.DeviceName, 0, &mon, 0)) {
            info.key = mon.DeviceID;
            desc = mon.DeviceString;
        }

        size_t pos = info.deviceName.find_last_not_of(L"0123456789");
        if (pos != std::wstring::npos && pos + 1 < info.deviceName.size())
            info.number = _wtoi(info.deviceName.c_str() + pos + 1);

        info.name = L"Display " + std::to_wstring(info.number) + L" - " + desc +
                    (info.primary ? L" (primary)" : L"");
        result.push_back(info);
    }
    return result;
}

bool GetCurrentMode(const std::wstring& deviceName, DisplayMode& out) {
    DEVMODEW dm;
    if (!ReadRaw(deviceName, ENUM_CURRENT_SETTINGS, dm)) return false;
    out.rotation = RotationOf(dm);
    out.width = (int)dm.dmPelsWidth;
    out.height = (int)dm.dmPelsHeight;
    out.refresh = (int)dm.dmDisplayFrequency;
    if (out.rotation == 90 || out.rotation == 270) std::swap(out.width, out.height);
    return true;
}

std::vector<DisplayMode> GetModes(const std::wstring& deviceName) {
    std::vector<DisplayMode> modes;
    DisplayMode cur;
    bool swap = false;
    if (GetCurrentMode(deviceName, cur)) swap = (cur.rotation == 90 || cur.rotation == 270);

    DEVMODEW dm;
    for (DWORD i = 0; ReadRaw(deviceName, i, dm); ++i) {
        if (dm.dmBitsPerPel < 32) continue;
        if (dm.dmDisplayFlags & DM_INTERLACED) continue;
        if (dm.dmDisplayFrequency <= 1) continue;

        DisplayMode m;
        m.width = (int)dm.dmPelsWidth;
        m.height = (int)dm.dmPelsHeight;
        m.refresh = (int)dm.dmDisplayFrequency;
        if (swap) std::swap(m.width, m.height);

        bool exists = std::any_of(modes.begin(), modes.end(), [&](const DisplayMode& x) {
            return x.width == m.width && x.height == m.height && x.refresh == m.refresh;
        });
        if (!exists) modes.push_back(m);
    }
    return modes;
}

std::wstring ApplyPreset(const Preset& p) {
    std::vector<DisplayInfo> displays = GetDisplays();
    auto it = std::find_if(displays.begin(), displays.end(),
                           [&](const DisplayInfo& d) { return d.key == p.displayKey; });
    if (it == displays.end()) return L"The display for this preset is not connected.";

    DEVMODEW dm;
    if (!ReadRaw(it->deviceName, ENUM_CURRENT_SETTINGS, dm))
        return L"Cannot read the current display settings.";

    bool swap = (p.rotation == 90 || p.rotation == 270);
    dm.dmPelsWidth = (DWORD)(swap ? p.height : p.width);
    dm.dmPelsHeight = (DWORD)(swap ? p.width : p.height);
    dm.dmDisplayFrequency = (DWORD)p.refresh;
    dm.dmDisplayOrientation = (DWORD)(p.rotation / 90); // DMDO_DEFAULT/90/180/270 = 0..3
    dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY |
                  DM_DISPLAYORIENTATION | DM_POSITION | DM_BITSPERPEL;

    LONG r = ChangeDisplaySettingsExW(it->deviceName.c_str(), &dm, nullptr, CDS_TEST, nullptr);
    if (r != DISP_CHANGE_SUCCESSFUL) return Describe(r);

    r = ChangeDisplaySettingsExW(it->deviceName.c_str(), &dm, nullptr, CDS_UPDATEREGISTRY, nullptr);
    if (r != DISP_CHANGE_SUCCESSFUL) return Describe(r);
    return L"";
}
