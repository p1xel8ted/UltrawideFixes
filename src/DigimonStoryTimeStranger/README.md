# Digimon Story Time Stranger Demo

Native x64 fix for the Steam demo. The game already draws its 3D scenes across any window, but menus, title screens, fades and dimming stop at 21:9 with black bars or a visible edge beside them. With the fix they fill the window too.

- Menu and message backgrounds reach both edges.
- HUD and menus sit in a 16:9 area by default and can be moved out to the edges.
- The bars during story scenes are gone. Movies keep their own shape.
- The startup logos are skipped.
- Coloured outlines and dark corners are taken out of the 3D view. Each can be turned back on.
- The monitor's own resolution is added to the game's list if it isn't there. It takes the place of a size too big for the monitor.
- The frame rate limit can go above 144 or be turned off. VSync is still in the game's Graphics Settings.

## Settings

Press **F5** in the game to open the settings window. Every change applies straight away and is saved to `DigimonStoryTimeStranger.Ultrawide.ini`.

| Setting | Values | Default |
| --- | --- | --- |
| `HUDAspect` | `Auto` or a ratio such as `21:9` | `16:9` |
| `UIAspect` | `Auto` or a ratio such as `21:9` | `16:9` |
| `FPSLimit` | 1 to 1000, or 0 for no cap | `0` |
| `FOVMultiplier` | 0.50 to 2.00 | `1.00` |
| `DisableChromaticAberration` | 1 removes coloured outlines, 0 keeps them | `1` |
| `DisableVignette` | 1 removes dark corners, 0 keeps them | `1` |

`UIAspect` also moves the button hints along the bottom, in menus and while exploring. `FOVMultiplier` works while exploring and in battle. Story scenes and special attacks keep their own framing.

`FPSLimit` replaces the Frame Rate option in the game's menu.

## Build and install

Run `.\build.ps1` in this folder using PowerShell and the [native build tools](../Native/README.md). Copy the ASI and the `Licenses` folder from `bin` alongside `Digimon Story Time Stranger.exe`. Copy the INI from this folder on a new install. Keep your existing INI when updating.

The fix needs an x64 ASI loader. The demo was tested with Ultimate ASI Loader as `winmm.dll`. Remove `DigimonStoryTimeStranger.Ultrawide.asi` to turn the fix off.
