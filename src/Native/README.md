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

### Writing setting help

Read the game's setting reader, where the fix applies it, and any reload or shortcut path. Describe the visible result and what turning it off restores. Use familiar language, include units and special values, and flag real limitations or costs. Skip generic performance advice. Mention multiplayer restrictions only where the game enforces them.

Each public control needs an explicit label and description. The build rejects missing help and labels that just space out the key. Existing titles use the catalogues in `Config/`, keyed by project and normalised setting name. Reuse the labels and wording in `Config/common.py` for the same effect across games. Put differences such as the affected screens and shortcuts in the per-game details. Different effects can use the same INI key, particularly `UIAspect`.

Keep equivalent controls in the same F5 section and order. The generator puts HUD width before menu width, groups camera and visual effects separately, and keeps dependent controls with their parent. It retains the original INI section and key for saving. Check the generated panels against `tests/test_config_schema.py` when adding a shared effect. A new project can supply help in comments before each key.

```ini
[Display]
; @label HUD width
; @help 16:9 brings the HUD closer to the centre. Auto uses the full window.
; @shortcut Ctrl+U
; @ui live aspect
HUDAspect=16:9

; @label Show the minimap
; @help Shows the map during play. Turn off to hide it.
; @ui live
MapEnabled=1

; @label Minimap opacity
; @help Set visibility from 0% (invisible) to 100% (solid).
; @detail Applies to the map background. Icons stay visible.
; @requires MapEnabled
; @experimental
; @ui live integer 0 100
MapOpacity=80

; @ui hidden
FirstRun=0
```

- Default menu and HUD widths to 16:9 in the shipped file, the game reader and resets, regardless of screen shape. Auto uses the full window at every ratio. Keep existing choices. F5 itself follows the window and DPI independently.
- Use `@detail` for additional context and `@shortcut` for an existing binding. Hover or Tab to see these and the shipped default. Use `@experimental` for unproven features and explain their limits. `@requires` names an earlier checkbox in the same section. Turning it off disables the dependent editor and preserves its value.
- Use `@ui live` only if the running fix actually applies edits. The default is restart. Pending reminders compare saved settings against the launch values and clear when reverted, including after closing and reopening F5.
- A new 0/1 key defaults to a checkbox and other unknown keys to text. Other controls include `@ui boolean`, `@ui text`, `@ui decimal 0.5 2` and `@ui choice Auto|16:9|21:9`. Use choice for fixed lists and aspect for custom ratios. The metadata does not implement game behaviour or shortcuts.
- Reserve F5 and check game bindings. Check navigation, scrolling, focus return, live effects, persistence, restart indicators and existing shortcuts in the game.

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
- `tests/SettingsCheck.cpp` checks the generated defaults, validation, file edits, reset and read-only failures using a temporary INI. Run `tests/test_config_schema.py` for the full project catalogue. The separate `tests/workflow.py` run renders the production panel on x86 and x64. It exercises MVCI and Midnight Suns with simulated client sizes and DPI, hover, keyboard navigation, scrolling, saving, reset, restart reminders, unload and regeneration on update.
- Package from the fresh ASI and adjacent `Licenses`. Keep `<name>.asi.build.json` beside the binary for package verification only. It records SHA-256, architecture, ImGui and mid-hook selection. Include the loader, clean settings and any other required notices in the distribution plan.

## Startup logs

Call `if (!StartLog(module)) return 0;` once on the startup thread with the ASI's `HMODULE`, before the first `Log`. Replace the old log path setup and deletion. Standalone fixes can include `../Native/NativeLog.h` and remove their local `Log` and `g_logPath`. Keep any game guards, privacy filters and INI setup.

Call `LogWhatIsLoaded()` after the startup header or on the existing first window reading. Standalone fixes using `NativeLog.h` call `LogGraphicsLibraries()` on their startup thread or existing initialization callback. Keep game guards and timing intact. The shared helper logs once per fix. The build checks these calls and runs single, mixed and empty snapshots in its disposable loader host.

The startup log records the game executable, the fix, loaded ASIs, local loaders, graphics libraries and matching tools. Each file gets a location (game directory, Windows system directory or other), product name, file version and SHA-256. Only the filename is printed. The hash identifies the file on disk at read time. Missing metadata shows as unknown and unreadable files show unavailable. Early exit can leave hashes unfinished.

A worker samples this process at startup and again around 2 and 10 seconds. It holds a reference to the ASI until the last check completes. Each distinct path is reported once. ReShade and Special K can be identified by paired exports even when renamed. A match based on a filename, extension or product resource is a clue. It does not establish a conflict or show whether effects are enabled. External tools with no identifiable module, in-memory mods and loads outside the sample windows can be missed.

The Windows BepInEx and MelonLoader builds use the same ModuleRules.inc list. Shared/PrepareHookChecks.cs inserts a startup call into the active plugin entry point in the intermediate build directory. The managed logger checks loaded assemblies as well as native modules. No separate DLL or rules file is shipped. Run python -B tests/Test-ModuleLog.py from the checkout root for the managed host regression. Native builds exercise the selected architecture with tests/LoaderModules.py.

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
python -I -B src/Native/tests/test_config_schema.py
python -B src/Native/tests/workflow.py
```

The last command also requires 64-bit Python 3.12+ and a .NET SDK supporting `dotnet new sln --format sln`. It creates temporary Unity and native projects, loads the inactive starter in a test process, then rebuilds with synthetic dependencies and failures. Append `--packager <path-to-package-release.py>` to test archive contents and missing notices. No game is launched.
