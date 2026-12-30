# Native ASI fixes

Use PowerShell 7, Python 3 on PATH as `python`, Visual Studio C++ x86/x64 tools and a Windows SDK. From the repo root, create a project for the verified process architecture (substitute `x86` for 32-bit games).

```powershell
.\src\new-fix.ps1 -Name ExampleGame -Native x64
.\src\ExampleGame\build.ps1
```

For updates, keep running the project's own script, for example `.\src\MVCI\build.ps1`. Builds stay in the project's `bin`. No game files are installed. The Unity command still takes `-Name`, `-Title` and `-GamePath`.

## F5 settings

Press **F5** with the game in focus to open the fix's settings. Press F5 or Escape to close. Use Tab, arrows and Space or the mouse. Enter confirms typed values. Reset all asks for confirmation. Changes save to the INI beside the ASI and the panel labels settings that need a restart. Existing shortcuts and hand edits still work.

The shared build generates the panel from `<project>.Ultrawide.ini` on every build, including updates. Edit the **shipped** defaults in the project directory. Never generate the panel from a player's file. Keep the ASI and INI basenames identical. Only the listed public keys are editable. Internal, Online, Probe and Debug sections stay private.

The generator recognises the current games' settings and treats new 0/1 values as checkboxes. Other unknown values get a text field. Add a comment immediately above a setting for a different control. Use `live` only when the fix already reads that value again while running. It labels the control and doesn't add a game-side reader.

```ini
[Display]
; @ui live aspect
HUDAspect=Auto
; @ui decimal 0.5 2
FOVMultiplier=1.00
; @ui integer 0 100
Opacity=80
; @ui choice Small|Medium|Large
TextSize=Medium
; @ui hidden
FirstRun=0
```

`@ui boolean` and `@ui text` are also available. Use `@ui live` alone to keep automatic control selection. Use `choice` when the game accepts only fixed ratios. For a new fix, reserve F5 and check the game's bindings. Check the final menu in the game, including focus, saving, restart labels and any existing shortcuts.

The ASI links [Dear ImGui v1.93.1](https://github.com/ocornut/imgui/releases/tag/v1.93.1) statically. The first build downloads a pinned archive and verifies its SHA-256. Later builds use the local cache. Distribute `Licenses/ImGui.txt` with the other notices. Players don't need a separate ImGui installation.

The manager starts from `StartLog` after the project's process guard. For a later build check, defer it as in Lion. F5 opens a game-owned Win32 tool window with its own Direct3D 11 software device. It doesn't replace the game's window procedure or share the game's graphics state. Games that already intercept device creation should ignore `NativeConfig::IsMenuThread()` as WARRIORS Abyss does. If the window can't open, the INI still works.

## What runs on each build

- `Build-Native.ps1` preprocesses the configured translation units and their active includes, including probe guards. List additional units in the project wrapper with `-Sources dllmain.cpp,Other.cpp`. Use unique file stems. The build uses the project's MinHook copy or MVCI's copy, preserving architecture, libraries, probe modes and assembly inputs.
- An active `#include <NativeMidHook.h>` selects [pinned SafetyHook](MidHook/README.md). Only those builds need CMake and first-use downloads. Use a persistent owner and a live `NativeMidChange` descriptor with `adjust.Change()` in the same transaction as its prerequisites.
- An active `#include <UnrealSlot.h>` selects the [isolated widget reader](Unreal/README.md). Supply `UnrealSlot.json` beside the project script. Missing or rejected capture evidence disables the reader with a build diagnostic. Gate its feature on `Reader::bind` and verify live object lifetime. Ordinary Unreal entry hooks require no SDK. Never copy generated headers into source.
- The build checks active project code for StartLog, a graphics library snapshot and a display monitor. It runs loader inventory tests, a disposable loader host, and synthetic target, rollback, geometry, input, marker and diagnostic tests at the selected bitness. A missing startup or monitor call or failing test blocks output. Other migration warnings flag missing API calls. Source checks cannot establish that a game actually reaches each call.
- The call test moves two matching functions, then redirects just the call. The second case must leave the dependent feature off and an unrelated feature working.
- `tests/Graphics.cpp` checks graphics setup diagnostics on every build, including successful status codes, concurrent retries, the per-stage message limit and the caller's last error.
- The same test checks that `NativeGraphics::DrawWithViewport` restores the original viewport after one draw and leaves declined, empty and multiple viewports alone. Each WARRIORS Abyss build also records the low-health glow draw and the next draw, then checks zero to three viewports on a Direct3D 11 software device (WARP).
- `tests/DisplayTests.cpp` checks that menu drawing and pointer input agree after switching from a wide to a tall window in both fit and span modes. Hyper Light Drifter also checks both menu scales and withholds its pointer report while either measured dimension is stale.
- `tests/Logging.py` builds a disposable starter directly with MSVC for the selected architecture. It checks normal and forced exits, then compares the previous log byte for byte after relaunch. It also checks the second log with a locked backup and with two and three copies running. It never loads the project's ASI. Check the project's startup path separately if the build warns about missing `StartLog`.
- `tests/SettingsCheck.cpp` checks the generated defaults, validation, file edits, reset and read-only failures using a temporary INI. The separate `tests/workflow.py` run renders the actual panel on x86 and x64 and checks keyboard navigation, saving, unload and regeneration on update.
- Package from the fresh ASI and adjacent `Licenses`. Keep `<name>.asi.build.json` beside the binary for package verification only. It records SHA-256, architecture, ImGui and mid-hook selection. Include the loader, clean settings and any other required notices in the distribution plan.

## Startup logs

Call `if (!StartLog(module)) return 0;` once on the startup thread with the ASI's `HMODULE`, before the first `Log`. Replace the old log path setup and deletion. Standalone fixes can include `../Native/NativeLog.h` and remove their local `Log` and `g_logPath`. Keep any game guards, privacy filters and INI setup.

Call `LogWhatIsLoaded()` after the startup header or on the existing first window reading. Standalone fixes using `NativeLog.h` call `LogGraphicsLibraries()` on their startup thread or existing initialization callback. Keep game guards and timing intact. The shared helper logs once per fix. The build checks these calls and runs single, mixed and empty snapshots in its disposable loader host.

An invalid module stops startup. If the log is busy or the backup fails, this launch writes to `<stem>-2.log` and leaves the other two alone. Logging is off only if that file is unavailable too. Keep `<stem>.log`, `<stem>.log.bak` (the previous session) and `<stem>-2.log` out of packages.

For new or updated fixes that already observe Direct3D setup calls, include `NativeGraphics.h`. Keep one `NativeGraphics::Stage` per call type. Immediately after the original call, create a local `NativeGraphics::Attempt attempt(stage, result, output)` with the returned HRESULT and the output object's double pointer. Keep it alive through the end of the callback to restore the caller's last error. Use `attempt.usable` before working with the object. Return the original result without changing the outputs. See the three setup calls in `WarriorsAbyss/dllmain.cpp`.

Each stage logs up to four distinct failed results per run, with the complete hexadecimal code and a Windows SDK name when known. A later usable result gets one success line. Keep the effect's actual activation log separate. Do not add graphics calls, hooks or per-frame messages for diagnostics.

## Adding game behaviour

The starter logs without modifying game behaviour when it has no verified targets. Its display monitor runs independently of layout. Set up the actual process guard and unpack timing before enabling features. In `Game.h` define named `Target` objects and list their addresses in `Targets`. Check unique matches, instruction semantics, data widths, bounds and ownership against the current game. Use `AddressIn` for checked references. After the shared scan, call `InstallEntry` or group `Require` and `Detour` steps in one `InstallFeature` per independent change. See [MVCI](../MVCI/dllmain.cpp) for grouping and menu exceptions. Its existing startup timing is game-specific.

When a feature depends on a direct call between two independently identified functions, scan both and include `Require("expected call", CallsTarget(caller, offset, callee))` in its installation checks. Count from the start of the caller pattern to the first byte after the E8 opcode. Keep the full instruction inside the pattern. For a game-specific check, move the sample and then change only the destination while both patterns still match once. See [Warriors Abyss](../WarriorsAbyss/tests/Install.cpp).

Call `View::Update` after layout per view with measured viewport, original canvas units and available observations. Use valid mappings for the appropriate layer and [check input, markers and clipping](NativeDisplay.md). Unknown measurements stay unset. Live framing, resizing, widget recreation, input and loader behaviour still need in-game verification.

## Before testing an installation

The test runner scans the directory of the actual game executable on new installs and updates. For a standalone check, use Python 3.11+ and the loader names and SHA-256 values from the reviewed distribution for that game and store. For a reviewed file use `@file` in place of the digest. Repeat `--loader` for each intentional proxy. With no approved digest the scan lists candidates and leaves the comparison unverified.

```powershell
python -I -B src/Native/tests/loader_inventory.py "$exe" --loader "winmm.dll=$sha256"
```

The inventory and startup log check the same names regardless of case, including `d3d8.dll`, `d3d10.dll`, `d3d12.dll`, `ddraw.dll`, `opengl32.dll` and `xinput1_4.dll`. Run `python -I -B src/Native/tests/LoaderModules.py` to check the startup log with disposable x86 and x64 hosts.

Both checks also cover `dinput.dll`, `xinput1_1.dll`, `xinput1_2.dll`, `xinput9_1_0.dll` and `xinputuap.dll`. A controller DLL name alone does not identify the loader. Only loaded copies beside the executable appear in the startup log.

The inventory reads files beside the executable. `OK` means the reviewed name and bytes match. `EXTRA` means the same bytes appear under another name. `DIFFERENT` and `MISSING` concern expected files. Unidentified wrappers, links and unreadable files stay `UNKNOWN`. These findings are advisory. Leave the files alone and compare with the actual module log after launch.

A `Loader:` line gives only the basename of a module loaded from beside the executable at the startup snapshot. System copies and later loads can be absent from these lines. The `Steam:` line lists detected graphics DLLs under `Graphics libraries loaded:` or says `none` when none of the checked names are present. This includes system copies and does not identify the active renderer. A name alone does not establish a conflict.

For camera changes, include [projected effects](NativeDisplay.md#projected-effects) when the scene uses them.

## Offline fixtures

```powershell
.\src\Native\tests\Targets.ps1
.\src\Native\tests\MidHook.ps1
python -B src/Native/tests/Logging.py
python -I -B src/Native/tests/MonitorHost.py
python -B src/Native/Unreal/test_slot.py -v
python -I -B src/Native/tests/test_loader_inventory.py -v
python -B src/Native/tests/workflow.py
```

The last command also requires 64-bit Python 3.12+ and a .NET SDK supporting `dotnet new sln --format sln`. It creates temporary Unity and native projects, loads the inactive starter in a test process, then rebuilds with synthetic dependencies and failures. Append `--packager <path-to-package-release.py>` to test archive contents and missing notices. No game is launched.
