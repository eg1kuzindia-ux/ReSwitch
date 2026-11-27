// Resolution Switcher - pure Win32 version.
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <algorithm>
#include <cwchar>
#include <functional>
#include <utility>
#include <string>
#include <vector>

#include "resource.h"
#include "display.h"
#include "settings.h"

#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT 0x4000
#endif

namespace {

constexpr UINT WM_TRAY = WM_APP + 1;
constexpr UINT WM_SHOWSETTINGS = WM_APP + 2;
constexpr UINT ID_TRAY_SETTINGS = 1900;
constexpr UINT ID_TRAY_EXIT = 1901;
constexpr UINT ID_PRESET_BASE = 2000;

constexpr wchar_t kWndClass[] = L"ResolutionSwitcherHiddenWindow";
constexpr wchar_t kAppName[] = L"Resolution Switcher";
constexpr wchar_t kRunValue[] = L"ResolutionSwitcher";

HINSTANCE g_inst = nullptr;
HWND g_hwnd = nullptr;   // hidden window: tray + hotkeys
HWND g_main = nullptr;   // settings dialog (modeless)
Settings g_settings;
HICON g_iconSmall = nullptr;
HICON g_iconBig = nullptr;
UINT g_taskbarCreated = 0;
NOTIFYICONDATAW g_nid = {};
std::vector<int> g_hotkeyIds;

// ---------------------------------------------------------------- helpers

std::wstring HotkeyToString(UINT mods, UINT vk) {
    if (!vk) return L"";
    std::wstring s;
    if (mods & MOD_CONTROL) s += L"Ctrl+";
    if (mods & MOD_ALT) s += L"Alt+";
    if (mods & MOD_SHIFT) s += L"Shift+";
    if (mods & MOD_WIN) s += L"Win+";

    LONG lparam = (LONG)(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC) << 16);
    switch (vk) {
    case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
    case VK_LEFT: case VK_UP: case VK_RIGHT: case VK_DOWN: case VK_NUMLOCK: case VK_DIVIDE:
        lparam |= (1 << 24); // extended key
        break;
    default: break;
    }
    wchar_t name[64] = {};
    if (GetKeyNameTextW(lparam, name, ARRAYSIZE(name)) > 0) s += name;
    else s += L"?";
    return s;
}

void ApplyStartupSetting(bool enable) {
    const wchar_t* subKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    if (enable) {
        std::vector<wchar_t> path(32768);
        GetModuleFileNameW(nullptr, path.data(), (DWORD)path.size());
        std::wstring cmd = L"\"" + std::wstring(path.data()) + L"\" --startup";
        RegSetKeyValueW(HKEY_CURRENT_USER, subKey, kRunValue, REG_SZ, cmd.c_str(),
                        (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, subKey, kRunValue);
    }
}

void ShowBalloon(const std::wstring& text, DWORD icon = NIIF_WARNING) {
    NOTIFYICONDATAW n = g_nid;
    n.uFlags = NIF_INFO;
    n.dwInfoFlags = icon;
    lstrcpynW(n.szInfoTitle, kAppName, ARRAYSIZE(n.szInfoTitle));
    lstrcpynW(n.szInfo, text.c_str(), ARRAYSIZE(n.szInfo));
    Shell_NotifyIconW(NIM_MODIFY, &n);
}

int NextPresetId() {
    int id = 0;
    for (const auto& p : g_settings.presets) id = std::max(id, p.id);
    return id + 1;
}

Preset* FindPreset(int id) {
    for (auto& p : g_settings.presets)
        if (p.id == id) return &p;
    return nullptr;
}

void ApplyAndReport(const Preset& p) {
    std::wstring err = ApplyPreset(p);
    if (!err.empty()) ShowBalloon(p.name + L": " + err);
}

void CreateDefaultPresets() {
    for (const auto& d : GetDisplays()) {
        DisplayMode m;
        if (!GetCurrentMode(d.deviceName, m)) continue;
        Preset p;
        p.id = NextPresetId();
        p.name = L"Default - Display " + std::to_wstring(d.number);
        p.displayKey = d.key;
        p.displayName = d.name;
        p.width = m.width;
        p.height = m.height;
        p.refresh = m.refresh;
        p.rotation = m.rotation;
        g_settings.presets.push_back(p);
    }
}

void RegisterHotkeys() {
    for (int id : g_hotkeyIds) UnregisterHotKey(g_hwnd, id);
    g_hotkeyIds.clear();

    std::wstring failed;
    for (const auto& p : g_settings.presets) {
        if (!p.hkVk) continue;
        if (RegisterHotKey(g_hwnd, p.id, p.hkMods | MOD_NOREPEAT, p.hkVk))
            g_hotkeyIds.push_back(p.id);
        else
            failed += L"\n" + p.name + L" (" + HotkeyToString(p.hkMods, p.hkVk) + L")";
    }
    if (!failed.empty())
        ShowBalloon(L"Could not register hotkey (used by another program?):" + failed);
}

HICON CreateAppIcon(int size) {
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP color = CreateCompatibleBitmap(screen, size, size);
    HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);

    auto S = [size](int v) { return v * size / 32; };
    struct Shape { RECT r; COLORREF c; };
    Shape shapes[] = {
        { { S(2), S(4), S(30), S(22) }, RGB(0, 120, 215) },     // monitor frame
        { { S(5), S(7), S(27), S(19) }, RGB(210, 235, 255) },   // screen
        { { S(14), S(22), S(18), S(26) }, RGB(0, 120, 215) },   // neck
        { { S(9), S(26), S(23), S(29) }, RGB(0, 120, 215) },    // base
    };

    HGDIOBJ old = SelectObject(dc, color);
    PatBlt(dc, 0, 0, size, size, BLACKNESS);
    for (auto& s : shapes) {
        HBRUSH b = CreateSolidBrush(s.c);
        FillRect(dc, &s.r, b);
        DeleteObject(b);
    }
    SelectObject(dc, mask);
    PatBlt(dc, 0, 0, size, size, WHITENESS);
    for (auto& s : shapes) FillRect(dc, &s.r, (HBRUSH)GetStockObject(BLACK_BRUSH));
    SelectObject(dc, old);

    ICONINFO ii = {};
    ii.fIcon = TRUE;
    ii.hbmColor = color;
    ii.hbmMask = mask;
    HICON icon = CreateIconIndirect(&ii);

    DeleteObject(color);
    DeleteObject(mask);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
    return icon;
}

// -------------------------------------------------------- settings dialog

int SelectedPresetId() {
    HWND lv = GetDlgItem(g_main, IDC_LIST);
    int i = ListView_GetNextItem(lv, -1, LVNI_SELECTED);
    if (i < 0) return 0;
    LVITEMW it = {};
    it.mask = LVIF_PARAM;
    it.iItem = i;
    ListView_GetItem(lv, &it);
    return (int)it.lParam;
}

void RefreshList() {
    if (!g_main) return;
    HWND lv = GetDlgItem(g_main, IDC_LIST);
    int selected = SelectedPresetId();
    ListView_DeleteAllItems(lv);

    std::vector<DisplayInfo> displays = GetDisplays();
    int row = 0;
    for (const auto& p : g_settings.presets) {
        LVITEMW it = {};
        it.mask = LVIF_TEXT | LVIF_PARAM;
        it.iItem = row;
        it.pszText = const_cast<LPWSTR>(p.name.c_str());
        it.lParam = p.id;
        ListView_InsertItem(lv, &it);

        bool connected = std::any_of(displays.begin(), displays.end(),
                                     [&](const DisplayInfo& d) { return d.key == p.displayKey; });
        std::wstring display = p.displayName + (connected ? L"" : L" (disconnected)");
        std::wstring res = std::to_wstring(p.width) + L" \u00D7 " + std::to_wstring(p.height);
        std::wstring hz = std::to_wstring(p.refresh) + L" Hz";
        std::wstring rot = std::to_wstring(p.rotation) + L"\u00B0";
        std::wstring hk = HotkeyToString(p.hkMods, p.hkVk);

        ListView_SetItemText(lv, row, 1, const_cast<LPWSTR>(display.c_str()));
        ListView_SetItemText(lv, row, 2, const_cast<LPWSTR>(res.c_str()));
        ListView_SetItemText(lv, row, 3, const_cast<LPWSTR>(hz.c_str()));
        ListView_SetItemText(lv, row, 4, const_cast<LPWSTR>(rot.c_str()));
        ListView_SetItemText(lv, row, 5, const_cast<LPWSTR>(hk.c_str()));

        if (p.id == selected)
            ListView_SetItemState(lv, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ++row;
    }
}

// ---- preset editor dialog

struct PresetDlgState {
    Preset p;
    bool isNew = false;
    std::vector<DisplayInfo> displays;
    std::vector<DisplayMode> modes;
    DisplayMode cur;
};

void FillRefreshRates(HWND dlg, PresetDlgState* st, int preferHz) {
    int rs = (int)SendDlgItemMessageW(dlg, IDC_RES, CB_GETCURSEL, 0, 0);
    SendDlgItemMessageW(dlg, IDC_HZ, CB_RESETCONTENT, 0, 0);
    if (rs < 0) return;
    DWORD data = (DWORD)SendDlgItemMessageW(dlg, IDC_RES, CB_GETITEMDATA, rs, 0);
    int w = LOWORD(data), h = HIWORD(data);

    std::vector<int> rates;
    for (const auto& m : st->modes)
        if (m.width == w && m.height == h && std::find(rates.begin(), rates.end(), m.refresh) == rates.end())
            rates.push_back(m.refresh);
    std::sort(rates.begin(), rates.end(), std::greater<int>());

    int pick = 0;
    bool found = false;
    for (size_t i = 0; i < rates.size(); ++i) {
        std::wstring t = std::to_wstring(rates[i]) + L" Hz";
        int idx = (int)SendDlgItemMessageW(dlg, IDC_HZ, CB_ADDSTRING, 0, (LPARAM)t.c_str());
        SendDlgItemMessageW(dlg, IDC_HZ, CB_SETITEMDATA, idx, rates[i]);
        if (!found && rates[i] == preferHz) { pick = idx; found = true; }
    }
    if (!found && st->cur.width == w && st->cur.height == h) {
        for (size_t i = 0; i < rates.size(); ++i)
            if (rates[i] == st->cur.refresh) { pick = (int)i; break; }
    }
    SendDlgItemMessageW(dlg, IDC_HZ, CB_SETCURSEL, pick, 0);
}

// wantW == 0 -> use the current mode of the selected display
void FillResolutions(HWND dlg, PresetDlgState* st, int wantW, int wantH, int wantHz) {
    int ds = (int)SendDlgItemMessageW(dlg, IDC_DISPLAY, CB_GETCURSEL, 0, 0);
    if (ds < 0 || ds >= (int)st->displays.size()) return;
    const DisplayInfo& d = st->displays[ds];

    st->modes = GetModes(d.deviceName);
    st->cur = DisplayMode();
    GetCurrentMode(d.deviceName, st->cur);
    if (wantW == 0) { wantW = st->cur.width; wantH = st->cur.height; wantHz = st->cur.refresh; }

    std::vector<std::pair<int, int>> res;
    for (const auto& m : st->modes) {
        std::pair<int, int> r(m.width, m.height);
        if (std::find(res.begin(), res.end(), r) == res.end()) res.push_back(r);
    }
    std::sort(res.begin(), res.end(), std::greater<std::pair<int, int>>());

    SendDlgItemMessageW(dlg, IDC_RES, CB_RESETCONTENT, 0, 0);
    int pick = 0;
    for (const auto& r : res) {
        std::wstring t = std::to_wstring(r.first) + L" \u00D7 " + std::to_wstring(r.second);
        int idx = (int)SendDlgItemMessageW(dlg, IDC_RES, CB_ADDSTRING, 0, (LPARAM)t.c_str());
        SendDlgItemMessageW(dlg, IDC_RES, CB_SETITEMDATA, idx, MAKELPARAM(r.first, r.second));
        if (r.first == wantW && r.second == wantH) pick = idx;
    }
    SendDlgItemMessageW(dlg, IDC_RES, CB_SETCURSEL, pick, 0);
    FillRefreshRates(dlg, st, wantHz);
}

UINT HotkeyfToMod(BYTE f) {
    UINT m = 0;
    if (f & HOTKEYF_SHIFT) m |= MOD_SHIFT;
    if (f & HOTKEYF_CONTROL) m |= MOD_CONTROL;
    if (f & HOTKEYF_ALT) m |= MOD_ALT;
    return m;
}

BYTE ModToHotkeyf(UINT m) {
    BYTE f = 0;
    if (m & MOD_SHIFT) f |= HOTKEYF_SHIFT;
    if (m & MOD_CONTROL) f |= HOTKEYF_CONTROL;
    if (m & MOD_ALT) f |= HOTKEYF_ALT;
    return f;
}

INT_PTR CALLBACK PresetDlgProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    PresetDlgState* st = (PresetDlgState*)GetWindowLongPtrW(h, DWLP_USER);

    switch (msg) {
    case WM_INITDIALOG: {
        st = (PresetDlgState*)l;
        SetWindowLongPtrW(h, DWLP_USER, (LONG_PTR)st);
        SetWindowTextW(h, st->isNew ? L"Add preset" : L"Edit preset");
        SetDlgItemTextW(h, IDC_NAME, st->p.name.c_str());

        st->displays = GetDisplays();
        int pick = 0;
        for (size_t i = 0; i < st->displays.size(); ++i) {
            SendDlgItemMessageW(h, IDC_DISPLAY, CB_ADDSTRING, 0, (LPARAM)st->displays[i].name.c_str());
            if (st->displays[i].key == st->p.displayKey) pick = (int)i;
            else if (st->isNew && st->displays[i].primary && pick == 0) pick = (int)i;
        }
        SendDlgItemMessageW(h, IDC_DISPLAY, CB_SETCURSEL, pick, 0);

        const wchar_t* rots[] = { L"0\u00B0", L"90\u00B0", L"180\u00B0", L"270\u00B0" };
        for (auto r : rots) SendDlgItemMessageW(h, IDC_ROT, CB_ADDSTRING, 0, (LPARAM)r);

        if (st->isNew) FillResolutions(h, st, 0, 0, 0);
        else FillResolutions(h, st, st->p.width, st->p.height, st->p.refresh);

        int rotIdx = st->isNew ? st->cur.rotation / 90 : st->p.rotation / 90;
        SendDlgItemMessageW(h, IDC_ROT, CB_SETCURSEL, rotIdx, 0);

        // Hotkey control: require Ctrl and/or Alt so plain keys can't be hijacked.
        SendDlgItemMessageW(h, IDC_HOTKEY, HKM_SETRULES, HKCOMB_NONE | HKCOMB_S,
                            MAKELPARAM(HOTKEYF_CONTROL | HOTKEYF_ALT, 0));
        if (st->p.hkVk)
            SendDlgItemMessageW(h, IDC_HOTKEY, HKM_SETHOTKEY,
                                MAKEWORD(st->p.hkVk, ModToHotkeyf(st->p.hkMods)), 0);
        return TRUE;
    }
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDC_DISPLAY:
            if (HIWORD(w) == CBN_SELCHANGE) FillResolutions(h, st, 0, 0, 0);
            return TRUE;
        case IDC_RES:
            if (HIWORD(w) == CBN_SELCHANGE) {
                int hs = (int)SendDlgItemMessageW(h, IDC_HZ, CB_GETCURSEL, 0, 0);
                int prefer = hs >= 0 ? (int)SendDlgItemMessageW(h, IDC_HZ, CB_GETITEMDATA, hs, 0) : 0;
                FillRefreshRates(h, st, prefer);
            }
            return TRUE;
        case IDC_HK_CLEAR:
            SendDlgItemMessageW(h, IDC_HOTKEY, HKM_SETHOTKEY, 0, 0);
            return TRUE;
        case IDOK: {
            int ds = (int)SendDlgItemMessageW(h, IDC_DISPLAY, CB_GETCURSEL, 0, 0);
            int rs = (int)SendDlgItemMessageW(h, IDC_RES, CB_GETCURSEL, 0, 0);
            int hs = (int)SendDlgItemMessageW(h, IDC_HZ, CB_GETCURSEL, 0, 0);
            int os = (int)SendDlgItemMessageW(h, IDC_ROT, CB_GETCURSEL, 0, 0);
            if (ds < 0 || rs < 0 || hs < 0 || os < 0) {
                MessageBoxW(h, L"Please choose display, resolution, refresh rate and rotation.",
                            kAppName, MB_ICONWARNING);
                return TRUE;
            }
            DWORD rd = (DWORD)SendDlgItemMessageW(h, IDC_RES, CB_GETITEMDATA, rs, 0);
            int hz = (int)SendDlgItemMessageW(h, IDC_HZ, CB_GETITEMDATA, hs, 0);

            WORD hk = (WORD)SendDlgItemMessageW(h, IDC_HOTKEY, HKM_GETHOTKEY, 0, 0);
            UINT vk = LOBYTE(hk);
            UINT mods = vk ? HotkeyfToMod(HIBYTE(hk)) : 0;

            if (vk) {
                for (const auto& other : g_settings.presets) {
                    if (other.id != st->p.id && other.hkVk == vk && other.hkMods == mods) {
                        std::wstring msg = L"The hotkey " + HotkeyToString(mods, vk) +
                                           L" is already used by preset \"" + other.name + L"\".";
                        MessageBoxW(h, msg.c_str(), kAppName, MB_ICONWARNING);
                        return TRUE;
                    }
                }
            }

            wchar_t name[256] = {};
            GetDlgItemTextW(h, IDC_NAME, name, ARRAYSIZE(name));

            st->p.displayKey = st->displays[ds].key;
            st->p.displayName = st->displays[ds].name;
            st->p.width = LOWORD(rd);
            st->p.height = HIWORD(rd);
            st->p.refresh = hz;
            st->p.rotation = os * 90;
            st->p.hkVk = vk;
            st->p.hkMods = mods;
            st->p.name = name;
            if (st->p.name.empty())
                st->p.name = std::to_wstring(st->p.width) + L"x" + std::to_wstring(st->p.height) +
                             L" @ " + std::to_wstring(hz) + L" Hz";
            EndDialog(h, IDOK);
            return TRUE;
        }
        case IDCANCEL:
            EndDialog(h, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

void EditPreset(int id) { // id == 0 -> new preset
    PresetDlgState st;
    if (id) {
        Preset* existing = FindPreset(id);
        if (!existing) return;
        st.p = *existing;
        st.isNew = false;
    } else {
        st.isNew = true;
    }

    if (DialogBoxParamW(g_inst, MAKEINTRESOURCEW(IDD_PRESET), g_main, PresetDlgProc, (LPARAM)&st) != IDOK)
        return;

    if (st.isNew) {
        st.p.id = NextPresetId();
        g_settings.presets.push_back(st.p);
    } else if (Preset* existing = FindPreset(st.p.id)) {
        *existing = st.p;
    }
    SaveSettings(g_settings);
    RegisterHotkeys();
    RefreshList();
}

// ---- main settings dialog

INT_PTR CALLBACK MainDlgProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case WM_INITDIALOG: {
        g_main = h;
        SendMessageW(h, WM_SETICON, ICON_BIG, (LPARAM)g_iconBig);
        SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)g_iconSmall);

        HWND lv = GetDlgItem(h, IDC_LIST);
        ListView_SetExtendedListViewStyle(lv, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        UINT dpi = GetDpiForWindow(h);
        if (!dpi) dpi = 96;
        const wchar_t* names[] = { L"Name", L"Display", L"Resolution", L"Refresh", L"Rotation", L"Hotkey" };
        const int widths[] = { 100, 150, 85, 55, 55, 100 };
        for (int i = 0; i < 6; ++i) {
            LVCOLUMNW c = {};
            c.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            c.pszText = const_cast<LPWSTR>(names[i]);
            c.cx = MulDiv(widths[i], (int)dpi, 96);
            c.iSubItem = i;
            ListView_InsertColumn(lv, i, &c);
        }
        CheckDlgButton(h, IDC_CHK_STARTUP, g_settings.runAtStartup ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(h, IDC_CHK_MINIMIZED, g_settings.startMinimized ? BST_CHECKED : BST_UNCHECKED);
        RefreshList();
        return TRUE;
    }
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDC_ADD:
            EditPreset(0);
            return TRUE;
        case IDC_EDIT: {
            int id = SelectedPresetId();
            if (id) EditPreset(id);
            return TRUE;
        }
        case IDC_DELETE: {
            int id = SelectedPresetId();
            Preset* p = id ? FindPreset(id) : nullptr;
            if (!p) return TRUE;
            std::wstring q = L"Delete preset \"" + p->name + L"\"?";
            if (MessageBoxW(h, q.c_str(), kAppName, MB_YESNO | MB_ICONQUESTION) != IDYES) return TRUE;
            g_settings.presets.erase(
                std::remove_if(g_settings.presets.begin(), g_settings.presets.end(),
                               [id](const Preset& x) { return x.id == id; }),
                g_settings.presets.end());
            SaveSettings(g_settings);
            RegisterHotkeys();
            RefreshList();
            return TRUE;
        }
        case IDC_APPLY: {
            int id = SelectedPresetId();
            if (Preset* p = id ? FindPreset(id) : nullptr) {
                std::wstring err = ApplyPreset(*p);
                if (!err.empty()) MessageBoxW(h, err.c_str(), kAppName, MB_ICONWARNING);
            }
            return TRUE;
        }
        case IDC_CHK_STARTUP:
            g_settings.runAtStartup = IsDlgButtonChecked(h, IDC_CHK_STARTUP) == BST_CHECKED;
            ApplyStartupSetting(g_settings.runAtStartup);
            SaveSettings(g_settings);
            return TRUE;
        case IDC_CHK_MINIMIZED:
            g_settings.startMinimized = IsDlgButtonChecked(h, IDC_CHK_MINIMIZED) == BST_CHECKED;
            SaveSettings(g_settings);
            return TRUE;
        }
        break;
    case WM_NOTIFY: {
        NMHDR* nm = (NMHDR*)l;
        if (nm->idFrom == IDC_LIST && nm->code == NM_DBLCLK) {
            int id = SelectedPresetId();
            if (id) EditPreset(id);
            return TRUE;
        }
        break;
    }
    case WM_CLOSE:
        ShowWindow(h, SW_HIDE); // keep running in the tray
        return TRUE;
    case WM_DESTROY:
        g_main = nullptr;
        break;
    }
    return FALSE;
}

void ShowSettings() {
    if (!g_main) CreateDialogW(g_inst, MAKEINTRESOURCEW(IDD_MAIN), nullptr, MainDlgProc);
    else RefreshList();
    if (!g_main) return;
    ShowWindow(g_main, IsIconic(g_main) ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow(g_main);
}

// ------------------------------------------------------------------- tray

void AddTrayIcon() {
    g_nid = {};
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY;
    g_nid.hIcon = g_iconSmall;
    lstrcpynW(g_nid.szTip, kAppName, ARRAYSIZE(g_nid.szTip));
    Shell_NotifyIconW(NIM_ADD, &g_nid);
}

void ShowTrayMenu() {
    HMENU menu = CreatePopupMenu();
    std::vector<int> ids; // menu index -> preset id

    for (const auto& d : GetDisplays()) {
        DisplayMode cur;
        bool haveCur = GetCurrentMode(d.deviceName, cur);

        AppendMenuW(menu, MF_STRING | MF_DISABLED, 0, d.name.c_str());
        bool any = false;
        for (const auto& p : g_settings.presets) {
            if (p.displayKey != d.key) continue;
            any = true;
            std::wstring label = p.name + L"  (" + std::to_wstring(p.width) + L"\u00D7" +
                                 std::to_wstring(p.height) + L" @ " + std::to_wstring(p.refresh) +
                                 L" Hz, " + std::to_wstring(p.rotation) + L"\u00B0)";
            std::wstring hk = HotkeyToString(p.hkMods, p.hkVk);
            if (!hk.empty()) label += L"\t" + hk;

            bool active = haveCur && cur.width == p.width && cur.height == p.height &&
                          cur.refresh == p.refresh && cur.rotation == p.rotation;
            AppendMenuW(menu, MF_STRING | (active ? MF_CHECKED : 0),
                        ID_PRESET_BASE + (UINT)ids.size(), label.c_str());
            ids.push_back(p.id);
        }
        if (!any) AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, L"(no presets)");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    }
    AppendMenuW(menu, MF_STRING, ID_TRAY_SETTINGS, L"Settings\u2026");
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Exit");

    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(g_hwnd); // required so the menu closes when clicking elsewhere
    UINT cmd = (UINT)TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN,
                                    pt.x, pt.y, 0, g_hwnd, nullptr);
    PostMessageW(g_hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);

    if (cmd == ID_TRAY_SETTINGS) {
        ShowSettings();
    } else if (cmd == ID_TRAY_EXIT) {
        DestroyWindow(g_hwnd);
    } else if (cmd >= ID_PRESET_BASE && cmd - ID_PRESET_BASE < ids.size()) {
        if (Preset* p = FindPreset(ids[cmd - ID_PRESET_BASE])) ApplyAndReport(*p);
    }
}

LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (g_taskbarCreated && msg == g_taskbarCreated) { // Explorer restarted
        AddTrayIcon();
        return 0;
    }
    switch (msg) {
    case WM_TRAY:
        if (l == WM_RBUTTONUP || l == WM_CONTEXTMENU) ShowTrayMenu();
        else if (l == WM_LBUTTONUP || l == WM_LBUTTONDBLCLK) ShowSettings();
        return 0;
    case WM_HOTKEY:
        if (Preset* p = FindPreset((int)w)) ApplyAndReport(*p);
        return 0;
    case WM_SHOWSETTINGS:
        ShowSettings();
        return 0;
    case WM_DISPLAYCHANGE:
        RefreshList();
        return 0;
    case WM_DESTROY:
        for (int id : g_hotkeyIds) UnregisterHotKey(h, id);
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        if (g_main) DestroyWindow(g_main);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}

} // namespace

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int) {
    g_inst = inst;

    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\ResolutionSwitcherSingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND other = FindWindowW(kWndClass, nullptr);
        if (other) PostMessageW(other, WM_SHOWSETTINGS, 0, 0);
        return 0;
    }

    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_HOTKEY_CLASS | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    g_iconSmall = CreateAppIcon(GetSystemMetrics(SM_CXSMICON));
    g_iconBig = CreateAppIcon(GetSystemMetrics(SM_CXICON));

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.lpszClassName = kWndClass;
    RegisterClassExW(&wc);
    // A normal (never shown) top-level window, so it also receives WM_DISPLAYCHANGE.
    g_hwnd = CreateWindowExW(0, kWndClass, kAppName, WS_OVERLAPPED, 0, 0, 0, 0,
                             nullptr, nullptr, inst, nullptr);
    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    LoadSettings(g_settings);
    if (!g_settings.initialized) { // first run: one default preset per display
        CreateDefaultPresets();
        g_settings.initialized = true;
        SaveSettings(g_settings);
    }
    ApplyStartupSetting(g_settings.runAtStartup);

    AddTrayIcon();
    RegisterHotkeys();

    bool fromStartup = wcsstr(GetCommandLineW(), L"--startup") != nullptr;
    if (!(fromStartup && g_settings.startMinimized)) ShowSettings();

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (g_main && IsDialogMessageW(g_main, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    DestroyIcon(g_iconSmall);
    DestroyIcon(g_iconBig);
    if (mutex) CloseHandle(mutex);
    return (int)m.wParam;
}
