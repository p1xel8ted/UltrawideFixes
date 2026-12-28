# 2XKO · Offline mode

This x64 ASI targets the original Windows 1.3.3 executable (Unreal 5.4.4). It activates only with the game's disconnected mode argument and a matching executable SHA-256. Launch through OfflineLauncher. The game must already be set up for offline play.

Run `./build.ps1` in PowerShell 7 to build `bin/Lion.Ultrawide.asi`. The meter layout needs the matching [Unreal widget SDK](../Native/Unreal/README.md) identified in `UnrealSlot.json` at build time. If validation fails, the build keeps the camera fix and the log reports why the widget reader is disabled. Run `./Test-Projection.ps1` for the projection and HUD tests. Neither command starts the game. The log uses the ASI name and sits beside it.

## Framing

Lion blends perspective and orthographic projections for its fighters. Widening only the perspective camera stretches them. The fix expands both matrices from the original centered 16:9 view each frame, keeping the vertical composition on wide displays and the horizontal composition on taller ones.

Only the scene renderer gets the expanded rectangle. The camera-mounted health bars use a separate projection query to choose their render target. Returning the full window there makes that target too wide and moves the bars down and left.

## Gameplay HUD

The two super meters and champion indicators share a scale box in `MainGameplayHUDForeground`. The fix follows both meter widgets to their common row and fits the enclosing scale box to the same centered 16:9 area as the health bars. It keeps the original margins and leaves sibling overlays alone. Resizing to 16:9 restores the original anchors. If the game supplies a different layout, the fix leaves it alone.

## Updating the fix

The stock executable exposes individual code pages as it runs. The fix checks the on-disk build, unwind data, unique callback pointer, live function bytes and neighboring virtual functions before using a private callback table for the active local player. It leaves the executable and shared class table untouched.

For a new game build, verify the local player layout and table length, the scene view call site, and both matrices and rectangles in `FSceneViewProjectionData` before updating the build check. Verify the capture, widget hierarchy, name pool and `UCanvasPanelSlot::SetAnchors` signature before refreshing the SDK manifest. Compare a fresh wide launch with the same match resized to 16:9 and back. Check fighter proportions, framing, the top HUD, both meters and champion indicators.
