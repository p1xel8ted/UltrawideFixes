# Brotato Ultrawide Fix 0.1.0

Run `./install.ps1 -GamePath 'E:\SteamLibrary\steamapps\common\Brotato'` in PowerShell from this folder, adjusting the path for your install. The installer adds a Godot autoload beside Brotato.exe. It leaves the game pack and Steam Workshop subscriptions alone. If you move the game, update the absolute path in override.cfg.

In **Options → Video**, select **HUD Aspect** for combat indicators and **UI Aspect** for menus. Auto uses the available width. Ctrl+U and Ctrl+P cycle the two settings respectively. Fixed layouts such as the solo shop keep their columns together in the centre. On small arenas the extra space outside the map shows the game's background.

Fullscreen uses a borderless window. VSync works alongside the game's Limit FPS setting. To keep the startup animation, close the game and set `"Skip Intro"=false` in `%APPDATA%\Brotato\UltrawideFix.cfg`. The log sits beside that file.

To uninstall, remove the UltrawideFix entry under [autoload] in override.cfg and delete UltrawideFix.gd and UltrawideFix.shader from the game folder. Delete override.cfg only if it has no other settings.
