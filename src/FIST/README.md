# F.I.S.T. Ultrawide

The fix keeps the height of the 16:9 view on wider screens. At 16:10 the game already shows extra height. The title menu, HUD and camera have independent controls.

## Installation

Build with `./src/FIST/build.ps1` from the repository root in PowerShell 7 with the Visual Studio x64 C++ tools. Run `./src/FIST/tests/Check.ps1 -GameExe <path>` to check the signatures against a local copy of the shipping executable.

Place these files beside `ZingangGame-Win64-Shipping.exe` in `ZingangGame/Binaries/Win64`.

- `FIST.Ultrawide.asi` from `bin`
- `FIST.Ultrawide.ini`
- Ultimate ASI Loader x64 as `winmm.dll` if a compatible loader is not already installed

The fix adds the monitor resolution to the video menu if needed and selects it on first launch. Subsequent launches use the saved choice. Exclusive fullscreen requests use borderless. Windowed mode remains available.

## Controls

| Shortcut | INI setting | Effect |
| --- | --- | --- |
| Ctrl+H | HUDAspect | Move the HUD in from the screen edges |
| Ctrl+I | UIAspect | Move the title choices and logo farther apart |
| Ctrl+Plus or Ctrl+Minus | FOVMultiplier | Adjust the gameplay field of view by 0.05 between 0.50 and 2.00 |
| Ctrl+0 | FOVMultiplier | Return to 1.00 with automatic framing still active |

Shortcuts save to the INI. You can edit the file while playing. The number pad also works for Plus, Minus and 0. The game uses U for Fire.

Auto keeps the HUD at the edges and the title menu centred within 16:9, including at 32:9 and wider. Shortcuts cycle through Auto, 16:9, 21:9 and 32:9, skipping duplicates and widths that would exceed the window. The pause and map screens stay inside their television artwork.

The multiplier applies while the camera follows the player. The title and separate scripted cameras keep their own field of view. Very wide views can reveal the ends of the scenery, especially at high multipliers.

The opening movie keeps its 16:9 proportions. At 16:10 it fits between narrow black bands so you can see the whole picture.

Check `FIST.Ultrawide.log` beside the ASI for hook results, display changes and settings. Remove the ASI to disable the fix. Keep the loader if other mods use it.
