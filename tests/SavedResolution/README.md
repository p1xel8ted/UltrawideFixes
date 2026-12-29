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

## Automatic registration

The Unity starter, Mono game-code refresh and managed build look for editable lists saved by position. A blank starter has nothing to register until source appears. The build checks the compiled source list and refreshed game code again, even if only game code changed. Registration lives in `obj/<project>.saved-resolution.json`. The build recreates it without editing the project or committing game source.

AutoMenu runs a single standard Unity menu's save and restore methods against simulated PlayerPrefs, a dropdown and a display. It supports an array or list of resolutions with a direct display request and standard labels. It checks the selected entry and request independently. It cannot establish the text of a custom label or live window behaviour.

- **UW001** blocks the build before copying the DLL if a detected menu needs an adapter or a registered menu disappears. Check the recorded inputs. Refresh missing source. Remove an obsolete registration only after confirming that the editable list was removed.
- **UW003** flags incomplete evidence such as a first-run write. Inspect the actual menu. Check indirect keys, serialized settings, other assemblies and IL2CPP even when discovery is silent.
- A registration marked `registered` awaits a build. Confirm `passed` and the named case results. Run `python -I -B tests/SavedResolution/test_build.py` to exercise discovery and the build in isolated projects.

## Adding a game adapter

1. For every new fix and update, trace list construction, selection, save and restore. Add the test during the same work if AutoMenu cannot exercise the whole path. Include relevant patches, platform overrides and all owners. A disabled menu, a fixed preset or a dimensions-only save needs no changing-list test.
2. Add a uniquely named PowerShell adapter in this folder. It accepts `ProjectDir` and `Libs` and returns C# source for a public subclass of `Scenarios` with the same name. See Kodama for dimensions and WildWoods for a separate settings assembly and multiple refresh rates. Keep game source and binaries local.
3. Implement `Relaunch`. Start with clean simulated preferences, choose `Wide` in `Original`, save through the real callback and restart with the supplied modes and monitor. If supplied, replace the stored position with `replaceIndex` before restarting. Return the options, selected index, displayed label and independent display request. Use index -1 and no request for an empty list. Include platform overrides in `AdditionalCases`.
4. Set `<SavedResolutionTest>AdapterName</SavedResolutionTest>` in the project. A registered adapter that goes missing fails the build. A matching project folder name also discovers the adapter automatically. The explicit setting avoids ambiguity for projects with the same folder name.
5. Confirm that a stale selection fails, then verify the corrected callbacks on the same inputs. Check the live label and window separately when changing runtime behaviour.
