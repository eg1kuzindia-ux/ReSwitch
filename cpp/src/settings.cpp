#include "settings.h"

namespace {

std::wstring FilePath() {
    wchar_t appdata[MAX_PATH * 2];
    DWORD n = GetEnvironmentVariableW(L"APPDATA", appdata, ARRAYSIZE(appdata));
    std::wstring dir = (n > 0 && n < ARRAYSIZE(appdata)) ? std::wstring(appdata) : std::wstring(L".");
    dir += L"\\ResolutionSwitcher";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\settings.ini";
}

std::wstring ReadStr(const std::wstring& file, const wchar_t* sec, const wchar_t* key) {
    std::vector<wchar_t> buf(2048);
    GetPrivateProfileStringW(sec, key, L"", buf.data(), (DWORD)buf.size(), file.c_str());
    return std::wstring(buf.data());
}

int ReadInt(const std::wstring& file, const wchar_t* sec, const wchar_t* key, int def) {
    return (int)GetPrivateProfileIntW(sec, key, def, file.c_str());
}

// Values are wrapped in quotes so that the INI API keeps spaces/quotes intact.
void WriteStr(const std::wstring& file, const wchar_t* sec, const wchar_t* key, const std::wstring& v) {
    std::wstring quoted = L"\"" + v + L"\"";
    WritePrivateProfileStringW(sec, key, quoted.c_str(), file.c_str());
}

void WriteInt(const std::wstring& file, const wchar_t* sec, const wchar_t* key, int v) {
    WritePrivateProfileStringW(sec, key, std::to_wstring(v).c_str(), file.c_str());
}

} // namespace

void LoadSettings(Settings& s) {
    s = Settings{};
    std::wstring f = FilePath();
    if (GetFileAttributesW(f.c_str()) == INVALID_FILE_ATTRIBUTES) return;

    s.initialized = ReadInt(f, L"General", L"Initialized", 0) != 0;
    s.runAtStartup = ReadInt(f, L"General", L"RunAtStartup", 1) != 0;
    s.startMinimized = ReadInt(f, L"General", L"StartMinimized", 1) != 0;
    int count = ReadInt(f, L"General", L"PresetCount", 0);

    for (int i = 0; i < count; ++i) {
        std::wstring sec = L"Preset" + std::to_wstring(i);
        Preset p;
        p.id = ReadInt(f, sec.c_str(), L"Id", 0);
        p.name = ReadStr(f, sec.c_str(), L"Name");
        p.displayKey = ReadStr(f, sec.c_str(), L"DisplayKey");
        p.displayName = ReadStr(f, sec.c_str(), L"DisplayName");
        p.width = ReadInt(f, sec.c_str(), L"Width", 0);
        p.height = ReadInt(f, sec.c_str(), L"Height", 0);
        p.refresh = ReadInt(f, sec.c_str(), L"Refresh", 0);
        p.rotation = ReadInt(f, sec.c_str(), L"Rotation", 0);
        p.hkMods = (UINT)ReadInt(f, sec.c_str(), L"HotkeyMods", 0);
        p.hkVk = (UINT)ReadInt(f, sec.c_str(), L"HotkeyVk", 0);
        if (p.id <= 0 || p.width <= 0 || p.height <= 0) continue;
        s.presets.push_back(p);
    }
}

void SaveSettings(const Settings& s) {
    std::wstring f = FilePath();

    // Recreate the file with a UTF-16 BOM so the INI API stores Unicode text.
    HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        const unsigned char bom[2] = { 0xFF, 0xFE };
        DWORD written = 0;
        WriteFile(h, bom, 2, &written, nullptr);
        CloseHandle(h);
    }

    WriteInt(f, L"General", L"Initialized", s.initialized ? 1 : 0);
    WriteInt(f, L"General", L"RunAtStartup", s.runAtStartup ? 1 : 0);
    WriteInt(f, L"General", L"StartMinimized", s.startMinimized ? 1 : 0);
    WriteInt(f, L"General", L"PresetCount", (int)s.presets.size());

    for (size_t i = 0; i < s.presets.size(); ++i) {
        const Preset& p = s.presets[i];
        std::wstring sec = L"Preset" + std::to_wstring(i);
        WriteInt(f, sec.c_str(), L"Id", p.id);
        WriteStr(f, sec.c_str(), L"Name", p.name);
        WriteStr(f, sec.c_str(), L"DisplayKey", p.displayKey);
        WriteStr(f, sec.c_str(), L"DisplayName", p.displayName);
        WriteInt(f, sec.c_str(), L"Width", p.width);
        WriteInt(f, sec.c_str(), L"Height", p.height);
        WriteInt(f, sec.c_str(), L"Refresh", p.refresh);
        WriteInt(f, sec.c_str(), L"Rotation", p.rotation);
        WriteInt(f, sec.c_str(), L"HotkeyMods", (int)p.hkMods);
        WriteInt(f, sec.c_str(), L"HotkeyVk", (int)p.hkVk);
    }

    WritePrivateProfileStringW(nullptr, nullptr, nullptr, f.c_str()); // flush cache
}
