# 2XKO · Offline mode

This x64 ASI targets the original Windows 1.3.3 executable (Unreal 5.4.4). It activates only with the game's disconnected mode argument and a matching executable SHA-256. Launch through OfflineLauncher. The game must already be set up for offline play.

Run `./build.ps1` in PowerShell 7 to build `bin/Lion.Ultrawide.asi`. The selection screens, Training pause menu and meter layout need the matching [Unreal widget SDK](../Native/Unreal/README.md) identified in `UnrealSlot.json` at build time. If validation fails, the build keeps the camera fix and the log reports why the widget reader is disabled. Run `./Test-Projection.ps1` for the projection and layout tests. Neither command starts the game. The log uses the ASI name and sits beside it.

## Framing

Lion blends perspective and orthographic projections for its fighters. Widening only the perspective camera stretches them. The fix expands both matrices from the original centered 16:9 view each frame, keeping the vertical composition on wide displays and the horizontal composition on taller ones.

Only the scene renderer gets the expanded rectangle. The camera-mounted health bars use a separate projection query to choose their render target. Returning the full window there makes that target too wide and moves the bars down and left.

## Extended walk area (Experimental)

Both experimental settings are under `[Gameplay]` in `Lion.Ultrawide.ini` beside the ASI. Save the file to apply either change during play.

| Setting | Default | Effect |
| --- | --- | --- |
| `WideWalkArea` (Experimental) | `0` | Keep the original 16:9 movement limit. Set to `1` to let both fighters move farther apart on wider screens. **F7** toggles and saves this setting. |
| `WalkAreaPercent` (Experimental) | `100` | Choose how much of the extra space to use when enabled. Use a whole number from `0` to `100`. At `50` you get half the extra space available within the stage walls. |

The stage walls stay in place. At 16:9 or narrower the game keeps its original spacing. An invalid value also keeps the original spacing. Setting the percentage to zero keeps the wider view and restores the original movement limit. Raising the limit lets players move apart without pushing them apart.

The fix checks for disconnected tournament mode, disabled online services and a local fight in progress. Network sessions, replays, spectating, validation and unrecognized states keep the original movement limit.

Run `./Test-Projection.ps1` to check the shipped INI, live reload, simulated F7 presses, movement limits, mode checks and assist entry alongside the projection and layout tests. It uses a temporary copy of the INI.

### Training checks on Corporate Core

| Client | Original or 0% | 50% | 100% |
| --- | ---: | ---: | ---: |
| 2560×1440 or 1920×1200 | 585 | 585 | 585 |
| 3440×1440 | 585 | 706 | 827 |
| 3200×900 | 585 | 937 | 1289 |
| 3200×600 | 585 | 1167.5 | 1750 |

These are maximum separations in game units. In 1.3.3, both strengths of Jinx's Fishbones and her assist rocket hit across all 1750 units in both directions. They dealt 80, 90 and 95 damage respectively. Her rapid-fire bullets stop short even at the original maximum spacing. Her horizontal ZAAAAPP! hit at 937 units and fell short at 1167.5. The fix leaves attack ranges, speed and damage alone.

On wide screens a close assist could appear partway across the screen, even with the original movement limit. The fix draws the first five frames of a standard assist from the wider edge when needed. This affects only the rendered approach in local play. It leaves the fighter's position, collision and Quick Tag placement alone. It skips assists that use multiple skeletal meshes.

## Champion and stage selection

In `PregameContent`, two world-space widgets draw the background and the controls. Each has a 1920×1080 size box. The game chooses the render target size separately, so a 1920×1200 window starts with 2133×1200 targets.

On taller landscape screens, the fix extends both layouts and render targets vertically and hides the bottom screen-shake mask. Equal padding above and below the foreground controls keeps the grids and prompts centered in a 1920×1080 area. At 1920×1200 the padding is 60 units on each side. The background and transition cover remain outside this padded area. Resizing to 16:9 clears the padding and restores the mask and original proportions.

The portrait and stage materials use the image height to sample their textures. Extending the layout alone enlarges the art and cuts off the sides. The fix compensates for that extra height in each animated material, including the separate voting panels and the full-screen stage reveal. At 1920×1200 the portrait factor is 1080/1200. The stage factor is 1078/1198 because the image has a one-unit inset at both edges. The stage title stays in the original 16:9 area.

For a new build, check both widget trees, the mask mesh and material, and the signatures of `SetDrawSize`, `SetHeightOverride`, `USizeBoxSlot::SetPadding`, `UOverlaySlot::SetPadding`, `SetScalarParameterValue` and `SetActorHiddenInGame`. Compare the same champion, stage preview, reveal and grids with stock. Check the scale and position of individual details near both edges, including after resizing to 16:9 and back.

## Training pause menu

The primary layout clips the menu to 16:9. The fix follows the active Training menu to its background blur and tinted border. It scales just those two layers around their center and gives each its own clipping bounds. The buttons, labels and input targets keep their original layout. Returning to 16:9 restores the original scale and clipping.

When updating, verify the active menu stack, the two fill slots, their pivots and the signatures of `UWidget::SetRenderScale` and `UWidget::SetClipping`. Resize with the menu open and reopen it after resuming play. Check the areas outside the HUD for exposed stage detail.

## Gameplay HUD

The two super meters and champion indicators share a scale box in `MainGameplayHUDForeground`. The fix follows both meter widgets to their common row and fits the enclosing scale box to the same centered 16:9 area as the health bars. It keeps the original margins and leaves sibling overlays alone. Resizing to 16:9 restores the original anchors. If the game supplies a different layout, the fix leaves it alone.

## Updating the fix

The stock executable exposes individual code pages as it runs. The fix checks the on-disk build, unwind data, unique callback pointer, live function bytes and neighboring virtual functions before using a private callback table for the active local player. It leaves the executable and shared virtual function table untouched.

For wider movement, verify the game manager's fixed-point separation, the level walls and the gameplay camera's far frame width. The fix caps the extra visible width at the remaining arena space, then adds the chosen percentage to the original separation. While the limit is extended, it redirects the reflected `GetMaxCharacterHorizontalSeparation` function so only the camera's `ComputeFarFrameWidth` and `GetFarthestChampDistanceHorizontal` calculations see the original limit. This keeps the zoom steady while the camera tracks the actual midpoint. Check both functions, fighter size and wall contact when toggling and resizing.

For a new game build, verify the local player layout and table length, the scene view call site, and both matrices and rectangles in `FSceneViewProjectionData` before updating the build check. Verify the capture, widget hierarchy, name pool and `UCanvasPanelSlot::SetAnchors` signature before refreshing the SDK manifest. Compare a fresh wide launch with the same match resized to 16:9 and back. Check fighter proportions, framing, the top HUD, both meters and champion indicators.
