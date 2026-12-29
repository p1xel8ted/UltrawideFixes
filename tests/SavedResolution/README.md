# Saved resolution checks

A game can remember a dropdown position even when the list changes between launches. These tests compare the chosen dimensions with both the menu label and the size requested from the display.

## Running the checks

Build the managed project normally with PowerShell 7.5 or newer on PATH. `src/Directory.Build.targets` runs the checks before copying a DLL to the output folder. It also checks the compiled BepInEx version against the file and any explicit project version. The checks run again on incremental builds.

To repeat the menu test alone from the repository root, run

```powershell
pwsh -NoProfile -File tests/SavedResolution/Test-SavedResolution.ps1 -ProjectDir src/Kodama/Kodama
```

Kodama requires its current decompiled menu source in `src/Kodama/libs/game_code/Assembly-CSharp`. Use `-Libs` to point to another copy of that game's refreshed libs directory. The test compiles only the relevant methods against in-memory controls. It never opens a game, changes monitors or accesses player preferences.

The controls run before the registered test. `-SelfTest` runs only those controls. A successful control result says nothing about a game's restore behaviour.

## Adding a menu

1. Trace the actual list, save and restore code. UW001 identifies possible index saves in compiled sources. It can miss indirect saves or flag a fixed preset. Inspect the game's own code even when the build is quiet.
2. Add a uniquely named PowerShell adapter in this folder. It accepts `ProjectDir` and `Libs` and returns C# source for a public subclass of `Scenarios` with the same name. See `Kodama.ps1` and `Kodama.cs`. Keep game source and binaries local.
3. Implement `Relaunch`. Start with clean simulated preferences, choose `Wide` in `Original`, save through the real callback and restart with the supplied modes and monitor. If supplied, replace the stored position with `replaceIndex` before restarting. Return the options, selected index, displayed label and independent display request. Use index -1 and no request for an empty list. Include platform overrides in `AdditionalCases`.
4. Set `<SavedResolutionTest>AdapterName</SavedResolutionTest>` in the project. A registered adapter that goes missing fails the build. A matching project folder name also discovers the adapter automatically. The explicit setting avoids ambiguity for projects with the same folder name.
5. Confirm that a stale selection fails, then verify the corrected callbacks on the same inputs. Check the live label and window separately when changing runtime behaviour.
