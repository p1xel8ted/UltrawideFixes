# 2XKO · Offline mode

This x64 ASI targets the original Windows 1.3.3 executable (Unreal 5.4.4). It activates only with the game's disconnected mode argument and a matching executable SHA-256. Launch through OfflineLauncher. The game must already be set up for offline play.

Run `./build.ps1` in PowerShell 7 to build `bin/Lion.Ultrawide.asi`. The selection screens, menu backgrounds and meter layout need the matching [Unreal widget SDK](../Native/Unreal/README.md) identified in `UnrealSlot.json` at build time. If validation fails, the build keeps the camera fix and the log reports why the widget reader is disabled. Run `./Test-Projection.ps1` for the projection and layout tests. Neither command starts the game. The log uses the ASI name and sits beside it.

## Framing

Lion blends perspective and orthographic projections for its fighters. Widening only the perspective camera stretches them. The fix expands both matrices from the original centered 16:9 view each frame, keeping the vertical composition on wide displays and the horizontal composition on taller ones.

Only the scene renderer gets the expanded rectangle. The camera-mounted health bars use a separate projection query to choose their render target. Returning the full window there makes that target too wide and moves the bars down and left.

## Vignette and console

Both are on by default and apply when the INI is saved or changed in the F5 panel.

| Setting | Section | Effect |
| --- | --- | --- |
| `DisableVignette` | `[Post-Processing]` | Removes the darkening at the corners. |
| `EnableConsole` | `[General]` | Opens the Unreal console with **~** in menus and local fights. Press once for the command line, again for the full console and again to close it. |

At `0` the game controls the vignette again, and the console is taken away.

`PostProcessing.h` clears the vignette bit in the viewport's show flags. There is no chromatic aberration setting, because 1.3.3 never shows the effect: it sets `r.SceneColorFringeQuality` to 0 whenever it applies its graphics settings. The Play menu, Avatar Studio and the lobbies do ask for it, so check that again for a new game build.

`Console.h` makes the engine's own console through `GameplayStatics.SpawnObject` and gives it to the viewport. It needs disconnected tournament mode with online services off, like the walk area, and is taken away for replays and spectating.

For a new game build, verify the object table address in `Objects.h`, the viewport's console slot (+0x40) and show flags (+0xB8), and the engine offset in `Console.h`.

## Extended walk area (Experimental)

Both experimental settings are under `[Gameplay]` in `Lion.Ultrawide.ini` beside the ASI. Save the file to apply either change during play.

| Setting | Default | Effect |
| --- | --- | --- |
| `WideWalkArea` (Experimental) | `0` | Keep the original 16:9 movement limit. Set to `1` to let both fighters move farther apart on wider screens. **F7** toggles and saves this setting. |
| `WalkAreaPercent` (Experimental) | `100` | Choose how much of the extra space to use when enabled. Use a whole number from `0` to `100`. At `50` you get half the extra space available within the stage walls. |

The stage walls stay in place. At 16:9 or narrower the game keeps its original spacing. An invalid value also keeps the original spacing. Setting the percentage to zero keeps the wider view and restores the original movement limit. Raising the limit lets players move apart without pushing them apart.

The fix checks for disconnected tournament mode, disabled online services and a local fight in progress. Network sessions, replays, spectating, validation and unrecognized states keep the original movement limit.

Run `./Test-Projection.ps1` to check the shipped INI, live reload, simulated F7 presses, movement limits, mode checks and assist entry alongside the projection and layout tests. It also covers the smoothing settings, the display clock, blends and particle matching, and runs the smoothing on a made-up scene of moving, stopping and replaced objects. It uses temporary copies of the INI.

### Training checks on Corporate Core

| Client | Original or 0% | 50% | 100% |
| --- | ---: | ---: | ---: |
| 2560×1440 or 1920×1200 | 585 | 585 | 585 |
| 3440×1440 | 585 | 706 | 827 |
| 3200×900 | 585 | 937 | 1289 |
| 3200×600 | 585 | 1167.5 | 1750 |

These are maximum separations in game units. In 1.3.3, both strengths of Jinx's Fishbones and her assist rocket hit across all 1750 units in both directions. They dealt 80, 90 and 95 damage respectively. Her rapid-fire bullets stop short even at the original maximum spacing. Her horizontal ZAAAAPP! hit at 937 units and fell short at 1167.5. The fix leaves attack ranges, speed and damage alone.

On wide screens a close assist could appear partway across the screen, even with the original movement limit. The fix draws the first five frames of a standard assist from the wider edge when needed. This affects only the rendered approach in local play. It leaves the fighter's position, collision and Quick Tag placement alone. It skips assists that use multiple skeletal meshes.

## Smooth motion (Experimental)

Turn on **Smooth motion in local fights** in the F5 panel or set `VisualInterpolation=1` under `[Experimental]`. It is off by default. It applies during local fights in disconnected tournament mode. Everything else keeps the game's 60 FPS limit and timing, including network sessions, replays, spectating, menus and unrecognized states. Changes apply when saved, also during a fight.

| Setting | Default | Effect |
| --- | --- | --- |
| `VisualInterpolation` | `0` | Set to `1` to draw extra frames between fight updates. |
| `BattleFPS` | `Unlimited` | Frame limit while smoothing is on. Use `Unlimited` or a whole number from `61` to `500`. |
| `BattleVSync` | `0` | Set to `1` to request VSync while smoothing is on. |

The fight still runs at 60 updates per second, so speed, damage, input and hit timing stay the same. The extra frames show the camera, fighters, poses, projectiles and moving particles part of the way between the last two updates. The picture can trail the fight by up to one update (about 17 ms). Flashes, colour changes and new particles can still step. An invalid value keeps the game's own timing.

`Pacing.h` clears the byte behind `lion.SyncEngineFramesWithSimulationFrames` and sets `t.MaxFPS` during a confirmed local fight, then puts both back. `Interpolation.h` reads what the engine is about to send to the renderer, lends it blended transforms and poses for the length of that call and takes them back. `Particles.h` gives the renderer private copies of particle data. The fight never sees a blended value.

Some stages, such as Grand Hall of Veneration, make the engine send everything before the picture is built. `Interpolation.h` notes what was waiting through Niagara's own entry in `OnWorldPreSendAllEndOfFrameUpdates`. Without that entry only the camera is smoothed on those stages, and the log says so.

Poses are read once per fight update. Hair and cloth are simulated on every rendered frame, so a pose that changes between updates does not mean the fighter moved.

For a new game build, verify the fight clock in `ALionGameManager` (+0x4F0, +0x910), both data addresses in `Pacing.h`, the component, mesh and Niagara fields used in `Interpolation.h` and `Particles.h`, and the addresses of `ULocalPlayer::GetViewPoint`, `DoDeferredRenderUpdates_Concurrent`, `SendAllEndOfFrameUpdates`, the list it calls first and the method table of Niagara's entry.

## Champion and stage selection

In `PregameContent`, two world-space widgets draw the background and the controls. Each has a 1920×1080 size box. The game chooses the render target size separately, so a 1920×1200 window starts with 2133×1200 targets.

On taller landscape screens, the fix extends both layouts and render targets vertically and hides the bottom screen-shake mask. Equal padding above and below the foreground controls keeps the grids and prompts centered in a 1920×1080 area. At 1920×1200 the padding is 60 units on each side. The background and transition cover remain outside this padded area. Resizing to 16:9 clears the padding and restores the mask and original proportions.

The portrait and stage materials use the image height to sample their textures. Extending the layout alone enlarges the art and cuts off the sides. The fix compensates for that extra height in each animated material, including the separate voting panels and the full-screen stage reveal. At 1920×1200 the portrait factor is 1080/1200. The stage factor is 1078/1198 because the image has a one-unit inset at both edges. The stage title stays in the original 16:9 area.

For a new build, check both widget trees, the mask mesh and material, and the signatures of `SetDrawSize`, `SetHeightOverride`, `USizeBoxSlot::SetPadding`, `UOverlaySlot::SetPadding`, `SetScalarParameterValue` and `SetActorHiddenInGame`. Compare the same champion, stage preview, reveal and grids with stock. Check the scale and position of individual details near both edges, including after resizing to 16:9 and back.

## Menu, pause and results backgrounds

The primary layout clips every menu to 16:9. `Backdrops.h` follows it to the screens on show and scales only their backgrounds around the centre, each with its own clipping. Buttons, labels and input targets keep their layout. Going back to 16:9 restores the original scale and clipping.

| Screen | Backgrounds |
| --- | --- |
| Pause menu in Training, Versus and The Climb | Blur and tint, stretched |
| Exit and option prompts | Shade, stretched |
| Versus results | Artwork enlarged in proportion, bottom gradient moved down to the edge |
| The Climb results and map | Artwork enlarged in proportion, map vignette stretched |
| The Climb game over | Tint stretched, banner widened |
| The Climb augment choice and victory | Shade, stretched |
| The Climb route | Made as tall as the window, same scale and width |
| The Climb difficulty menu | Map artwork enlarged in proportion through its margins |
| Champions and Settings tabs | Artwork enlarged in proportion |
| Epilepsy warning, connection notice and title | Artwork enlarged in proportion |
| Main menu | Flat panel behind the champion, enlarged in the 3D level |

The opening movie is a finished 16:9 video. It keeps its shape and its bars.

The difficulty menu opens with an animation that writes the scale of its artwork after the fix has run. Its margins and picture size are changed instead, by matching amounts, so the menu still measures 1920x1080 and its cards stay put. The game also stops drawing the 3D view behind some menus. When no view has been drawn for a tenth of a second, the fix updates backgrounds from the layout's own projection query.

The Climb's route draws its lines and a scroll shadow in its own 16:9 rectangle, while its icons show past it. In a taller window the route gets negative margins at the top and bottom, so its lines reach the edges. The list inside gets the same margins back, otherwise the game scrolls the selected marker under the boss panel. Its two scroll shadows are turned off while it shows past its ends.

The main menu has one small level per champion and skin, `MAP_HomeScreen_*`, all with the same camera and panel (`HomeScreen.h`). The camera is turned 1.2 degrees, so the panel gets 2% more than the window needs.

The log names each background it changes, and each screen it passes that has none listed. To add one, find its layers in the widget asset and add them to `screens[]`. A new widget that only holds other screens goes in `holders[]`. A layer is skipped unless its slot fills the screen as expected.

When updating, verify the menu stack, the slots, their pivots and the signatures of `UWidget::SetRenderScale`, `UWidget::SetClipping`, `UOverlaySlot::SetPadding` and `USceneComponent::SetRelativeScale3D`. Check the brush size in `UImage` too. Resize with each screen open and reopen it afterwards.

## Gameplay HUD

The two super meters and champion indicators share a scale box in `MainGameplayHUDForeground`. The fix follows both meter widgets to their common row and fits the enclosing scale box to the same centered 16:9 area as the health bars. It keeps the original margins and leaves sibling overlays alone. Resizing to 16:9 restores the original anchors. If the game supplies a different layout, the fix leaves it alone.

## Updating the fix

The stock executable exposes individual code pages as it runs. The fix checks the on-disk build, unwind data, unique callback pointer, live function bytes and neighboring virtual functions before using a private callback table for the active local player. It leaves the executable and shared virtual function table untouched.

For wider movement, verify the game manager's fixed-point separation, the level walls and the gameplay camera's far frame width. The fix caps the extra visible width at the remaining arena space, then adds the chosen percentage to the original separation. While the limit is extended, it redirects the reflected `GetMaxCharacterHorizontalSeparation` function so only the camera's `ComputeFarFrameWidth` and `GetFarthestChampDistanceHorizontal` calculations see the original limit. This keeps the zoom steady while the camera tracks the actual midpoint. Check both functions, fighter size and wall contact when toggling and resizing.

For a new game build, verify the local player layout and table length, the scene view call site, and both matrices and rectangles in `FSceneViewProjectionData` before updating the build check. Verify the capture, widget hierarchy, name pool and `UCanvasPanelSlot::SetAnchors` signature before refreshing the SDK manifest. Compare a fresh wide launch with the same match resized to 16:9 and back. Check fighter proportions, framing, the top HUD, both meters and champion indicators.
