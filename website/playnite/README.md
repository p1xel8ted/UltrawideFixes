# Playnite sync for Ultrawide Requests

The extension adds other stores to the private **My Games** view. Steam syncs
directly from Valve in the [Worker](../worker/README.md#private-game-library).
The extension needs no Steam key or moderator token.

## Find fixes and mods

In Playnite Desktop, right-click a single game and open **Fixes and mods**.
Choose an entry to visit its project page. The submenu appears when the public
catalogue contains a match. Steam uses its app ID, other stores use the exact
title and skip ambiguous matches. The extension reads the public registry at
startup and every six hours. It retries after 15 minutes on failure and keeps
the last successful result for the session. Looking up a game runs locally.

## Install on Windows

1. Install [Playnite](https://playnite.link/) and complete its first-run
   wizard. Connect the stores you use. Include uninstalled games where
   supported. Check the sign-ins and finish the first import.
2. Use the desktop settings to run Playnite at Windows startup, closed to
   the tray. Enable library updates at startup. Exit Playnite completely.
3. Use PowerShell 7.2 or later, the .NET SDK and the .NET Framework 4.8.1
   targeting pack. Install the Worker dependencies and prepare its ignored
   live configuration. Sign in with Wrangler for the first installation.
4. Run the following from the repository root, substituting the deployed
   Worker origin. Rotation replaces the previous upload token and disconnects
   any other installation.

```powershell
./website/playnite/Install.ps1 -RotateToken -WorkerOrigin https://ultrawide-requests.example.workers.dev
```

For an extension update, run `./website/playnite/Install.ps1` without
arguments. After reinstalling Windows, use the rotation command again.
The upload credential is protected for the current Windows user in
`%LOCALAPPDATA%\UltrawideRequests\library.dpapi`. Keep that file outside Git.

## Verify

Start Playnite Desktop, update the game library and check the Playnite
timestamp in **My Games**. Playnite refreshes at startup. While it remains
open, the extension checks every 15 minutes for a refresh due after 24 hours.
It uses the desktop library update command when available and waits for any
game tracked by Playnite to exit. To resend the current list immediately,
choose **Sync My Games with Ultrawide Requests** from the extensions menu.
If a transfer fails, Playnite shows a notification and retries in 30 minutes.

Only imported names and store labels leave the PC. The supported stores
are Amazon Games, Battle.net, EA app, Epic Games, GOG, Humble, itch.io,
Ubisoft Connect and Xbox. Manual entries, Steam imports, identified EA
subscriptions, console-only Xbox entries and GOG or Humble extras are
excluded. Some integrations cannot distinguish permanent ownership from
subscription access. Store matches from Playnite are suggestions for review.
