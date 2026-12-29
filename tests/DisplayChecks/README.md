# Display regressions

Managed builds run `Test-DisplayCallbacks.ps1` through `Test-ManagedFix.ps1` before copying the plugin. It selects the [Crow Country](../CrowCountry/README.md) and [Gestalt](../Gestalt/README.md) camera checks by project. It checks the four known [video hooks](../VideoPlayback/README.md) and looks for new hooks in games with compiled VideoPlayer sources. A failed camera assertion stops the build. A playback warning leaves a build available to check the actual texture owner. No build starts a game.

The test runner calls `check.py` with the reviewed game folder, build and a function that runs one isolated trial. It checks playback discovery independently and keeps callback and observed results separate. An unknown sizing implementation needs an adapter. For new hooks, provide the full-screen owner and a distinct fixed-size control. A corrected final frame cannot erase an earlier failure.

## Render size at a fixed aspect

Run this comparison for pixel-dependent effects and buffers on any loader. Keep the standard 3200×600 trial. Test the same scene and pose at a higher internal resolution, normally 5120×960. Use a supported render scale if needed. The window and screenshot can differ from the render size. Record the actual target or viewport used by the effect. A desktop mode, requested resolution or scaled screenshot cannot establish this.

For each size, run stock and candidate with the same settings and uninterrupted focus. Measure frames and elapsed seconds over a repeatable interval of at least three seconds. Compare framing at the same aspect within each mode. Confirm unchanged limits, refresh, quality and effect state. Preserve captures and inspect them separately.

The runner looks for a large change in mean frame time, comparing high to low. It flags at least twice the pixel-count ratio or a candidate ratio at least twice both 1 and the stock ratio. These are review thresholds. No particular resolution is presumed faulty. A suspected change triggers a complete repeat. For a repeated slowdown the runner also compares two sets with the effect disabled when available. A shared slowdown warrants game investigation. Candidate-only changes warrant a fix review. Neither establishes causation.

Run `python -I -B tests/DisplayChecks/test_pixels.py` to check scheduling and classification with controlled data. It exercises missed internal targets, ordinary scaling, framing changes, unstable repeats and shared versus candidate slowdowns. Real gameplay needs a game-specific harness. Exit 1 flags an observed fault for review, 2 means unverified. Keep missing evidence open.
