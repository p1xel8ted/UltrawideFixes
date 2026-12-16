# Kena: Bridge of Spirits

Local Windows build 0.1.0 for Steam 10345375 (game 2.08, Unreal 4.27.2).

Kena already widens its gameplay camera. The fix keeps that view at the default setting, expands the pause background and lets you position the gameplay HUD separately from the title and pause controls. It also routes exclusive requests made through the game's fullscreen setter to borderless.

During in-engine sequences the fix checks for a camera rendering into a narrower, centred region. It expands that region horizontally while keeping the vertical framing. Full-width cameras and pre-rendered video retain their original framing. Bars can remain on video.

## Build and install

Run `.\src\Kena\build.ps1` from the repository root with Visual Studio C++ build tools installed. The build uses the repository's NativeFix header and the MinHook sources and licence in `src\MVCI\minhook`.

Place the following files next to `Kena\Binaries\Win64\Kena-Win64-Shipping.exe`.

- `bin\Kena.Ultrawide.asi` from the build
- `Kena.Ultrawide.ini`
- Ultimate ASI Loader x64 as `winmm.dll` if a compatible loader is not already installed

The fix writes `Kena.Ultrawide.log` in the same folder. Remove the ASI to disable it. Keep the loader if other mods use it.

## Settings

Press **Right Ctrl+U** to cycle the gameplay HUD or **Right Ctrl+I** to cycle the title and pause controls. Kena binds Left Ctrl to Dodge. If you bind Right Ctrl, U or I in Kena, the affected shortcut yields to your saved binding.

Each press saves one change. The cycle starts at Auto (16:9), then goes through 21:9, 32:9 and Full before returning to Auto. It skips duplicate widths and presets that don’t fit the current window. At 16:9 or narrower there’s only one layout.

Edit the INI and save it while the game is running to change either width. Auto keeps the original centred layout. Full uses the entire window. Fixed choices are 16:9, 21:9 and 32:9. A value wider than the window falls back to Auto.

Use **Right Ctrl** with **+/=** or **-** to change the gameplay field of view in steps of 0.05. Use the unshifted key or the numpad plus and minus keys. **Right Ctrl+Numpad 0** resets the multiplier to 1.00 with Num Lock on or off. Kena binds the top-row 0 separately. The shortcuts save immediately and yield to conflicting saved bindings.

| Option | Default | Effect |
| --- | --- | --- |
| HUDAspect | Auto | Positions the gameplay HUD. |
| UIAspect | Auto | Positions the title menu, pause buttons and Back prompt. The pause and Options backgrounds always fill the screen. |
| FOVMultiplier | 1.00 | Multiplies the current vertical gameplay FOV from 0.50 to 2.00. Changes apply live. |
| SkipIntro | 1 | Skips the startup movie. Set to 0 before launch to keep it. |

The loading illustration keeps its original proportions. Black space can appear beside it on wide displays.
