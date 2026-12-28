# KYOTO XANADU -the Blooming Phantom- Demo

Native x64 fix for the Steam demo (Ver. 1.00). It expands the world horizontally on wider screens and vertically on taller screens. Movies keep their original proportions. Fullscreen uses a borderless window at desktop resolution. The game still controls frame rate, VSync and graphics quality.

## Controls

Hold **Right Ctrl** and press one key. Left Ctrl stays available for dodging and high-speed mode.

| Key | Action |
| --- | --- |
| U | Cycle the gameplay HUD width |
| I | Cycle the interface width |
| + or − | Change gameplay FOV by 0.05× |
| 0 | Reset to the game's FOV |

The FOV controls also work on the numeric keypad. The multiplier runs from 0.50× to 2.00×. Story cameras keep their own angles.

Auto uses the window width. The shortcuts cycle through narrower sizes that fit, then return to Auto. The fix remembers both widths and the FOV in `KyotoXanadu.Ultrawide.ini`. Set `SkipIntro=0` to watch the two studio logos.

The fix checks the game's current key bindings. If a shortcut conflicts, check `KyotoXanadu.Ultrawide.log` for the replacement.

## Build and install

Run `.\build.ps1` in this folder using PowerShell and the [native build tools](../Native/README.md). Copy the ASI and its MinHook notice from `bin` alongside `kyoto_xanadu.exe`. Copy the INI from this folder on a new install. Keep your existing INI when updating.

The fix needs an x64 ASI loader. The demo was tested with Ultimate ASI Loader as `dxgi.dll`. Use one loader. Remove `KyotoXanadu.Ultrawide.asi` to disable the fix.
