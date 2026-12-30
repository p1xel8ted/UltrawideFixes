# Katanaut Ultrawide Fix 0.1.0

Copy `UltrawideFix.gd` and `override.cfg` into the game folder, beside Katanaut.exe. If you already have an override.cfg, add the UltrawideFix line to its [autoload] section instead.

The view follows the window at any shape. It shows more to the sides on wide screens and more above and below at 16:10. Menus stay centred at their normal size, with shading and fades across the whole screen. The first launch turns on the game's own **Ultrawide** option. Turn it off in the settings to go back to 16:9 with bars.

| Keys | Setting | Choices |
|---|---|---|
| Ctrl+U | HUD Aspect | Auto, 16:9, 21:9, 21.5:9, 32:9 (only those that fit) |
| Ctrl+L | Frame Rate Limit | Unlimited, 30 and up to your monitor's refresh rate |

If you have bound Ctrl, U or L to something in the game, the fix picks another key. The log lists the ones in use. VSync in the game's settings still applies and can hold the frame rate below the limit.

The logos after the loading bar are skipped. To see them, close the game and set `"Skip Intro"=false` in `%APPDATA%\Katanaut\UltrawideFix.cfg`. The log, `UltrawideFix.log`, is in the same folder, with the one from the launch before as `UltrawideFix.log.bak`. If another program has the log open, the fix writes to `UltrawideFix-2.log` instead.

Rooms were built for 16:9, so you will see empty space past the edges of some of them.

To uninstall, delete `UltrawideFix.gd` and `override.cfg` from the game folder. If override.cfg has other settings, remove only the UltrawideFix line.
