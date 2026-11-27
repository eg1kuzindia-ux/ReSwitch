#pragma once
#include <windows.h>
#include <string>
#include <vector>

struct Preset {
    int id = 0;
    std::wstring name;
    std::wstring displayKey;   // identifies the monitor
    std::wstring displayName;  // shown in UI
    int width = 0;             // "landscape" size, before rotation
    int height = 0;
    int refresh = 0;
    int rotation = 0;          // 0 / 90 / 180 / 270
    UINT hkMods = 0;           // MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_WIN
    UINT hkVk = 0;             // 0 = no hotkey
};

struct Settings {
    bool initialized = false;
    bool runAtStartup = true;
    bool startMinimized = true;
    std::vector<Preset> presets;
};

void LoadSettings(Settings& s);
void SaveSettings(const Settings& s);
