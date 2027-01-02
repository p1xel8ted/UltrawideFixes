# Digimon Story Time Stranger Demo

Native x64 fix for the Steam demo. The game already draws its 3D scenes across any window, but menus, title screens, fades and dimming stop at 21:9 with black bars or a visible edge beside them. With the fix they fill the window too.

- Menu and message backgrounds reach both edges.
- HUD and menus sit in a 16:9 area by default and can be moved out to the edges.
- The bars during story scenes are gone. Movies keep their own shape.
- The startup logos are skipped.
- Coloured outlines and dark corners are taken out of the 3D view. Each can be turned back on.
- The primary monitor's resolution replaces an oversized entry if missing, or the smallest entry if every size fits.
- The frame rate limit can go above 144 or be turned off. VSync is still in the game's Graphics Settings.

## Settings

Press **F5** in the game to open the settings window. Every change applies straight away and is saved to `DigimonStoryTimeStranger.Ultrawide.ini`.

| Setting | Values | Default |
| --- | --- | --- |
| `HUDAspect` | `Auto` or a ratio such as `21:9` | `16:9` |
| `UIAspect` | `Auto` or a ratio such as `21:9` | `16:9` |
| `FPSLimit` | 0 for unlimited, -1 for the game setting, -2 for the primary monitor's current refresh rate, or 1 to 1000 FPS | `0` |
| `FOVMultiplier` | 0.50 to 2.00 | `1.00` |
| `DisableChromaticAberration` | 1 removes coloured outlines, 0 keeps them | `1` |
| `DisableVignette` | 1 removes dark corners, 0 keeps them | `1` |

`UIAspect` also moves the button hints along the bottom, in menus and while exploring. `FOVMultiplier` works while exploring and in battle. Story scenes and special attacks keep their own framing.

Select **Custom ratio** in F5 to enter a width such as `20:9` or `2.39:1`. A wider choice uses the whole window until it fits.

Use `FPSLimit=-1` to follow the Frame Rate option in Graphics Settings. VSync remains under the game's control and can limit the frame rate even on Unlimited. Fixed-step recording keeps its original timing.

## Build and install

Run `.\build.ps1` in this folder using PowerShell and the [native build tools](../Native/README.md). Copy the ASI and the `Licenses` folder from `bin` alongside `Digimon Story Time Stranger.exe`. Copy the INI from this folder on a new install. Keep your existing INI when updating.

The fix needs an x64 ASI loader. The demo was tested with Ultimate ASI Loader as `winmm.dll`. Remove `DigimonStoryTimeStranger.Ultrawide.asi` to turn the fix off.
