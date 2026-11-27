#pragma once
#include <string>
#include <vector>
#include "settings.h"

struct DisplayInfo {
    std::wstring deviceName;   // e.g. \\.\DISPLAY1 (used for API calls)
    std::wstring key;          // monitor device id (used to match presets)
    std::wstring name;         // text for the UI
    int number = 0;
    bool primary = false;
};

struct DisplayMode {
    int width = 0;
    int height = 0;
    int refresh = 0;
    int rotation = 0;
};

// Width/height of modes are always reported "landscape" (not swapped by rotation).
std::vector<DisplayInfo> GetDisplays();
bool GetCurrentMode(const std::wstring& deviceName, DisplayMode& out);
std::vector<DisplayMode> GetModes(const std::wstring& deviceName);

// Returns an empty string on success, otherwise an error message.
std::wstring ApplyPreset(const Preset& p);
