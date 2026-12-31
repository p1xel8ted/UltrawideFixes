# LIVE A LIVE Ultrawide

Build with `./src/LiveALive/build.ps1` from the repository root using PowerShell 7 and the x64 Visual Studio C++ tools.

Place these files beside `LIVEALIVE-Win64-Shipping.exe` in `LIVEALIVE/Binaries/Win64`.

- `LiveALive.Ultrawide.asi` from `bin`
- `LiveALive.Ultrawide.ini`
- Ultimate ASI Loader x64 as `winmm.dll` if a compatible loader is not already installed

## Behaviour

The fix extends centred 16:9 perspective cameras horizontally on wide screens and vertically on taller screens. The title background expands after the logo reveal. Chapter Select fills the screen too, with its sky mirrored at each side. The final chapter's hero select does the same with its own sky.

Pre-rendered chapter movies and the ending credits keep their original 16:9 picture so the clips line up with the scenery between them. The wider view returns in gameplay.

Press F5 in the game to open the fix's settings. Changes save to the INI. The startup logo setting takes effect on the next launch.

| Shortcut | INI setting | What changes |
| --- | --- | --- |
| Ctrl+U | HUDAspect | Width of the battle and field HUD |
| Ctrl+I | UIAspect | Width of the Present Day fighter selection and tutorial prompts |
| Ctrl+Plus / Ctrl+Minus | FOVMultiplier | Free-roam and main battle field of view in 0.05 steps from 0.50 to 2.00 |
| Ctrl+0 | FOVMultiplier | Restore the game's field of view at 1.00 |
| Ctrl+O | DisableDepthOfField | Toggle depth of field. 0 keeps the game's effect and 1 disables it |
| Grave accent (the key below Esc on a US keyboard) | EnableConsole | Open the Unreal console, expand it or close it. Changing this setting requires a restart |

The console and both post-processing overrides default to on. In F5, **Remove coloured outlines** (`DisableChromaticAberration`) removes colour fringing and **Remove dark corners** (`DisableVignette`) removes the vignette. Turn either off to restore the game's effect immediately. The game determines which console commands are available.

The shortcuts save to the INI. You can also edit these settings while playing. The number pad works for Plus, Minus and 0.

The HUD, fighter selection and tutorial prompts default to 16:9. Auto uses the available width. F5 lists only the widths that fit the current window. If you shrink the window below a saved width, the game uses the full width until your choice fits again. The shortcuts cycle through Auto, 16:9, 21:9 and 32:9, skipping widths that would look the same or exceed the window. Menu backdrops fill the screen.

The same FOV setting applies while the field camera follows the player and during normal battle turns. The game keeps its own field of view for event cameras, scripted attacks and the main menu. The multiplier resumes when the gameplay camera returns.

Several battlefields now show more of their surroundings, including Namkiat's steps, the riverbank, the snow around Tula Han's ring and the Near Future skyline. The scenery also continues beyond the original view in Public Park, in the Imperial China opening and along the approach to Ode Castle. These additions have no collision and leave the battle grid and walking routes unchanged.

Some sets still have visible edges at extreme fields of view. Indoor stages and deliberately dark backgrounds keep their original framing.

Requests for exclusive fullscreen through the game's mode setter use borderless. Windowed requests stay windowed.

`SkipIntro=1` skips all four startup logos, including Square Enix. Set it to `0` before launch to play them. The autosave prompt remains.

## Diagnostics

Check `LiveALive.Ultrawide.log` beside the ASI for target matches, installation results and viewport changes. Remove the ASI to disable the fix. Keep the loader if other mods use it.
