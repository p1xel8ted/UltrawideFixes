# Vampire Survivors Ultrawide

Tested with the Steam version 1.17.129 (app 1794680).

This version does not need BepInEx. The older BepInEx plugin (0.2.6) is still in `VampireSurvivors-BepInEx`.

Build with `./src/VampireSurvivors/build.ps1` from the repository root using PowerShell 7 and the x64 Visual Studio C++ tools.

Place these files beside `VampireSurvivors.exe`.

- `VampireSurvivors.Ultrawide.asi` from `bin`
- `VampireSurvivors.Ultrawide.ini`
- Ultimate ASI Loader x64 as `winmm.dll` if a compatible loader is not already installed

If the BepInEx version was installed, delete `winhttp.dll`. BepInEx 6.0.0-be.793, which came with it, crashes game version 1.17.129 at startup even with no plugins. BepInEx also does not start while Ultimate ASI Loader is installed as `winmm.dll`, so other BepInEx mods will not load beside this fix.

## Behaviour

The game keeps play inside a 16:10 area and centres its menus in a 16:10 box. The fix uses the whole window for play and removes the side bars. At 16:10 and narrower the game is left as it is.

Weapons, pickups and enemies work from the size of the play area, so more of the stage is in play on a wider screen. Turn off ExpandSpawnZone to go back to the original area with the wider view.

The warning and landing screens are skipped.

Press F5 in the game to open the fix's settings. Changes save to the INI.

| INI setting | Default | What changes |
| --- | --- | --- |
| HUDAspect | 16:9 | Width of the experience bar, timer, weapons and gold during a run |
| UIAspect | 16:9 | Width of the menus, level up, treasure, pause and other panels |
| FrameRateLimit | Unlimited | Frame rate limit. Enter a number, Unlimited, or Game to use the slider in the game's options |
| ExpandSpawnZone | 1 | Uses the whole window for play. F9 switches it during a run |

Auto uses the full window. If you shrink the window below a saved width, the full width is used until your choice fits again. Shading, backdrops and fades always reach the edges.

The frame rate limit only applies with VSync turned off in the game.

Your monitor's size is added to the game's resolution list, and full screen is borderless.

Most stages repeat a square map that can be narrower than the window. The game draws four copies of it. The fix moves one of them to the side that would be empty, and adds more where four are not enough. The added ones are only pictures, so enemies can walk through their walls until they reach the real map.

Other stages have one map that ends. Near its left or right end a wide window shows past it, so the fix carries the border on with the map's own tiles. These are only pictures too.

Adventure title art is made for 16:9 and is mirrored out to the window's edges. So are the castle and sky in the Castlevania credits. The video at the end of those credits keeps its 16:9 shape.

If you resize the window during a run, the coloured glass in the shops keeps its old width until the next run.

In Gallo Tower the side room stands on columns that stop in mid-air, which only a very wide window shows. The fix continues them down to the next room.

## Diagnostics

Check `VampireSurvivors.Ultrawide.log` beside the ASI for target matches, installation results and what was changed on each screen. Remove the ASI to disable the fix. Keep the loader if other mods use it.
