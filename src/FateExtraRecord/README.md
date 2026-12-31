# Fate/EXTRA Record Ultrawide

Tested with the Steam demo (app 4379410, build 26911277).

Build with `./src/FateExtraRecord/build.ps1` from the repository root using PowerShell 7 and the x64 Visual Studio C++ tools. Run `./src/FateExtraRecord/tests/Checks.ps1` for the layout and camera checks.

Place these files beside `Record-Win64-Shipping.exe` in `Record/Binaries/Win64`.

- `FateExtraRecord.Ultrawide.asi` from `bin`
- `FateExtraRecord.Ultrawide.ini`
- Ultimate ASI Loader x64 as `winmm.dll` if a compatible loader is not already installed

## Behaviour

The game draws everything in a 16:9 box. The fix fills the window, with a wider view on wide screens and a taller one at 16:10. Real-time cutscenes fill it too. Movies keep their own shape.

The company logos are skipped.

Press F5 in the game to open the fix's settings. Changes save to the INI.

| INI setting | Default | What changes |
| --- | --- | --- |
| HUDAspect | 16:9 | Width of the exploration and battle HUD |
| UIAspect | 16:9 | Width of conversations and button prompts. The title, pause, settings and save screens stay in the centre |
| EnableConsole | 1 | Opens the Unreal console with ~. Changing this needs a restart |
| FOVMultiplier | 1.00 | Field of view while you control the camera, from 0.50 to 2.00 |
| DisableChromaticAberration | 1 | Removes colour fringing |
| DisableVignette | 1 | Removes the dark corners |

Auto uses the full window. If you shrink the window below a saved width, the full width is used until your choice fits again. Shading, backdrops and fades always reach the edges.

Your monitor's size is added to the game's resolution list, and Full Screen is borderless.

The artwork behind the pause and settings pages is stretched on wide screens. It has no edge that can be repeated cleanly.

The game already has a frame rate limit, an Unlimited option and V-Sync, so the fix leaves those alone.

## Diagnostics

Check `FateExtraRecord.Ultrawide.log` beside the ASI for target matches, installation results and what was changed on each screen. Remove the ASI to disable the fix. Keep the loader if other mods use it.
