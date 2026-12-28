# 2XKO · Offline mode

This x64 ASI targets the original Windows 1.3.3 executable (Unreal 5.4.4). It activates only with the game's disconnected mode argument and a matching executable SHA-256. Launch through OfflineLauncher. The game must already be set up for offline play.

Run `./build.ps1` in PowerShell 7 to build `bin/Lion.Ultrawide.asi`. Run `./Test-Projection.ps1` for the projection tests. Neither command starts the game. The log uses the ASI name and sits beside it.

## Framing

Lion blends perspective and orthographic projections for its fighters. Widening only the perspective camera stretches them. The fix expands both matrices from the original centered 16:9 view each frame, keeping the vertical composition on wide displays and the horizontal composition on taller ones.

Only the scene renderer gets the expanded rectangle. The camera-mounted health bars use a separate projection query to choose their render target. Returning the full window there makes that target too wide and moves the bars down and left. The bottom meters already follow the screen edges.

## Updating the fix

The stock executable exposes individual code pages as it runs. The fix checks the on-disk build, unwind data, unique callback pointer, live function bytes and neighboring virtual functions before using a private callback table for the active local player. It leaves the executable and shared class table untouched.

For a new game build, verify the local player layout and table length, the scene view call site, and both matrices and rectangles in `FSceneViewProjectionData` before updating the build check. Compare a fresh wide launch with the same match resized to 16:9. Check fighter proportions, framing, the top HUD and both bottom corners.
