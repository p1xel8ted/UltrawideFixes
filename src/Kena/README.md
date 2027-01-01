# Kena: Bridge of Spirits

Local Windows build 0.1.1 for Steam 10345375 (game 2.08, Unreal 4.27.2).

Kena already widens its gameplay camera. The fix keeps that view at the default setting, expands the pause background and lets you position the gameplay HUD separately from the title, pause and journal controls. It also routes exclusive requests made through the game's fullscreen setter to borderless.

Photo mode keeps the vertical framing of a 16:9 shot on wider screens and shows more at the sides. Use Kena’s own zoom controls to compose a photo. The gameplay FOV multiplier resumes when you leave photo mode.

During in-engine sequences the fix expands narrower, centred camera views horizontally while keeping the vertical framing. Full-width cameras keep their original framing. Story movies fit the screen at their original proportions. Any space around the picture stays black.

## Build and install

Run `.\src\Kena\build.ps1` from the repository root with Visual Studio C++ build tools installed. The build uses the repository's NativeFix header and the MinHook sources and licence in `src\MVCI\minhook`.

Place the following files next to `Kena\Binaries\Win64\Kena-Win64-Shipping.exe`.

- `bin\Kena.Ultrawide.asi` from the build
- `Kena.Ultrawide.ini`
- Ultimate ASI Loader x64 as `winmm.dll` if a compatible loader is not already installed

The fix writes `Kena.Ultrawide.log` in the same folder. Remove the ASI to disable it. Keep the loader if other mods use it.

## Settings

Press **F5** to edit the fix. Changes save to the INI. The console setting takes effect on the next launch. The startup logo is skipped automatically. Story movies still play.

Use Kena’s graphics menu for VSync and the frame limit. Its presets are 30, 60, 120, 144, 165, 240 and Unlimited. For a different cap, select Unlimited and enter `t.MaxFPS 180` in the console, replacing 180 with the desired FPS. Restart the game to return to the saved menu setting.

Press **Right Ctrl+U** to cycle the gameplay HUD or **Right Ctrl+I** to cycle the title, pause and journal controls. Kena binds Left Ctrl to Dodge. If you bind Right Ctrl, U or I in Kena, the affected shortcut yields to your saved binding.

Each press saves one change. The cycle starts at 16:9, then goes through 21:9, 32:9 and Auto before returning to 16:9. It skips duplicate widths and presets that don’t fit the current window. At 16:9 or narrower there’s only one layout.

Edit the INI and save it while the game is running to change either width. Auto and Full both use the entire window. Fixed choices are 16:9, 21:9 and 32:9. A value wider than the window falls back to Auto.

Use **Right Ctrl** with **+/=** or **-** to change the gameplay field of view in steps of 0.05. Use the unshifted key or the numpad plus and minus keys. **Right Ctrl+Numpad 0** resets the multiplier to 1.00 with Num Lock on or off. Kena binds the top-row 0 separately. The shortcuts save immediately and yield to conflicting saved bindings.

| Option | Default | Effect |
| --- | --- | --- |
| HUDAspect | 16:9 | Positions the gameplay HUD. |
| UIAspect | 16:9 | Positions the title menu, pause buttons, journal controls and Back prompt. The map and menu backgrounds fill the screen. |
| FOVMultiplier | 1.00 | Multiplies the current vertical gameplay FOV from 0.50 to 2.00. Changes apply live. |
| EnableConsole | 1 | Press **~** or **F10** to enter Unreal commands. Set to 0 and restart to leave the console as shipped. |
| DisableChromaticAberration | 1 | Removes colour fringes in the player view. Set to 0 for Kena’s original effect. |
| DisableVignette | 1 | Removes corner shading in the player view. Set to 0 for Kena’s original shading. Separate menu and gameplay overlays are unchanged. |

The loading illustration keeps its original proportions. Black space can appear beside it on wide displays.

## Verification on Steam build 10345375

Kena 2.08 uses both effects. The final player view on the title screen reached 0.15 scene fringe and 0.50 vignette. A forest gameplay view measured 0 and 0.108 respectively. All four switch combinations were checked in the title view. The fix changes the completed blend for that view only. It leaves camera and volume settings intact so switching removal off restores the next game blend.

The cooked assets include menu, journal, spirit mask, healing and dead-zone vignette materials and a photo mode adjustment. These are separate from the two engine fields. The asset name search found no custom chromatic aberration material. In the opening sequence, scene fringe reached 0.20 and vignette reached 0.35. Both removals worked independently.

In World 2 at Mid Terraces the player view reported zero fringe and 0.2794 vignette. Turning removal on reduced vignette to zero. Tests included a nearby enemy spawn, attacks and a shield block. The shield and enemy effects remained visible. This sample does not cover every damage effect or boss.

All 19 PC story movies are 3840×1600. The full-screen video widget could put the image inside a 16:9 canvas with margins on all four sides at 48:9. The fix gives the game's ScaleBox the entire window. The original black background and fade stay in place. Simulated playback requests used the game's Bink player and full-screen widget. Samples of all 19 movies measured 1440×600 at 3200×600 with both menus and HUD set to 16:9. Lighthouse also fitted 16:10, 16:9, 21:9 and 32:9 during live resizing. Gameplay FOV resumed after playback. These checks exclude natural story triggers, full-length playback, audio sync, subtitles and World 3 real-time scenes.

The photo pawn adds UI_PM_Root_C to the viewport. Its prompt bar is a child. The camera keeps horizontal FOV fixed, so at the same zoom its original vertical projection scale went from 1.97531 at 1920×1080 to 5.92593 at 3200×600. The fix restored 1.97531 at 3200×600, including with the gameplay multiplier at 1.35. The 1920×1200 view retained its original scale of 1.77778.

The native FPS selector applies the FPSLimit sections in DefaultGameUserSettings.ini. The final preset sets t.MaxFPS to zero. Presentation captures confirmed different frame intervals at the lower presets and Unlimited, and a sync interval of 1 with VSync on and 0 with it off. No simulation, frame pacing or sync override is installed.
