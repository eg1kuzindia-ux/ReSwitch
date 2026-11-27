# Resolution Switcher

A small Windows tray app to quickly change **screen resolution, refresh rate and rotation** of any display.

* Lives in the system tray. Right-click the icon to pick a preset (grouped by display, the active one is checked).
* Presets are created by you (Settings -> Add...) and belong to one concrete display.
* On the first run a **default preset** (current resolution / refresh rate / rotation) is created for every connected display.
* Every preset can have a **global hotkey** (e.g. `Ctrl+Alt+1`) and a **rotation** of 0 / 90 / 180 / 270 degrees.
* Optional **run at Windows startup**, optionally minimized to tray (both are toggles in the settings window).
* Closing the settings window keeps the app in the tray. Use tray -> Exit to quit.

Two independent implementations with the same behaviour:

| Folder    | Tech                         | Notes                         |
|-----------|------------------------------|-------------------------------|
| `csharp/` | C# / WPF / .NET 8            | settings in `%APPDATA%\ResolutionSwitcher\settings.json` |
| `cpp/`    | C++17 / pure Win32 API       | no dependencies, settings in `%APPDATA%\ResolutionSwitcher\settings.ini` |

## Build: C# (.NET 8 SDK, Windows)

```
cd csharp
dotnet build -c Release
# single exe (framework-dependent, needs .NET 8 Desktop Runtime):
dotnet publish -c Release -r win-x64 --self-contained false -p:PublishSingleFile=true
# or fully self-contained (bigger):
dotnet publish -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true
```
Output: `csharp/bin/Release/net8.0-windows/win-x64/publish/ResolutionSwitcher.exe`

## Build: C++ (CMake 3.16+)

Visual Studio 2019/2022 (MSVC):
```
cd cpp
cmake -S . -B build -A x64
cmake --build build --config Release
```
MinGW-w64:
```
cd cpp
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
Output: `cpp/build/Release/ResolutionSwitcher.exe` (MSVC) or `cpp/build/ResolutionSwitcher.exe` (MinGW).
You can also just open the `cpp` folder in Visual Studio ("Open Folder").

## Notes

* Startup is registered in `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` (no admin rights needed) with the `--startup` argument.
  If you move the exe, just start it once more to update the path.
* A preset stores the resolution as the "landscape" size; for 90/270 degrees the width/height are swapped automatically when applying.
* Hotkeys are registered globally; if another program already owns a combination you get a tray notification.
  In the C++ version the hotkey must contain Ctrl and/or Alt, the C# version also accepts F-keys alone.
* Changes are persisted (the registry), i.e. the mode stays after reboot, same as changing it in Windows settings.
* Presets of a disconnected display are kept (shown as "disconnected") and hidden in the tray menu until it is plugged in again.

## GitHub Actions

`.github/workflows/build.yml` builds both versions on every push / pull request and uploads the exes as workflow artifacts.
Push a tag like `v1.0.0` to also publish both exes as a GitHub Release.
Put the contents of this folder (`csharp/`, `cpp/`, `.github/`) in the repository root.
