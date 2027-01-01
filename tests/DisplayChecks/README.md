# Display regressions

Managed builds run `Test-DisplayCallbacks.ps1` through `Test-ManagedFix.ps1` before copying the plugin. It selects the [Crow Country](../CrowCountry/README.md) and [Gestalt](../Gestalt/README.md) camera checks by project. It checks the four known [video hooks](../VideoPlayback/README.md) and looks for new hooks in games with compiled VideoPlayer sources. A failed camera assertion stops the build. A playback warning leaves a build available to check the actual texture owner. No build starts a game.

The test runner calls `check.py` with the reviewed game folder, build and a function that runs one isolated trial. It checks playback discovery independently and keeps callback and observed results separate. An unknown sizing implementation needs an adapter. For new hooks, provide the full-screen owner and a distinct fixed-size control. A corrected final frame cannot erase an earlier failure.

On new fixes and updates, playback comparisons also check [movie framing through transitions](../VideoPlayback/README.md#measuring-the-picture). Recognized layouts without a direct buffer callback get the picture check alone. Use `"playback": "picture"` for custom player layouts and `"playback": true` where a buffer test is required. Neither can suppress a detected callback. Previous captures are measured again and require the same frame data.

The test launcher also schedules Unity frame diagnostics for affected managed builds. It supplies a checker for the two candidate launches, `cycle` and `report`. Each launch needs its own log with uninterrupted measurements and short and long interval counts for stable positive caps with VSync off. Inspect `frames.txt` alongside `results.json`. These counts describe the observed intervals. They do not identify the cause of a delay.

## Render size at a fixed aspect

Run this comparison for pixel-dependent effects and buffers on any loader. Keep the standard 3200×600 trial. Test the same scene and pose at a higher internal resolution, normally 5120×960. Use a supported render scale if needed. The window and screenshot can differ from the render size. Record the actual target or viewport used by the effect. A desktop mode, requested resolution or scaled screenshot cannot establish this.

For each size, run stock and candidate with the same settings and uninterrupted focus. Measure frames and elapsed seconds over a repeatable interval of at least three seconds. Compare framing at the same aspect within each mode. Confirm unchanged limits, refresh, quality and effect state. Preserve captures and inspect them separately.

When a render scale setting should leave the window alone, set `display.pixels.fixedClient` to its expected drawable size in physical pixels, for example `[5120, 960]`. Use the same window for both internal sizes with and without the fix. Measure the client area independently in every trial, including effect-off controls. The capture may have another size. Compare the HUD and controls in the saved pictures. Omit `fixedClient` for modes that intentionally resize the window.

Without `fixedClient`, the runner compares the two measured stock client sizes automatically, including on older plans. If they match, the candidate must keep that size at both render targets. If they differ, the runner reports both sizes and assumes no fixed window. The same rule applies separately with the effect off. No adapter changes are needed.

A repeated client mismatch flags a window fault even when frame time is unchanged. Changes in client size across repeats or between enabled and disabled controls leave the timing comparison unverified. Resolve the size mismatch before drawing conclusions about slowdowns.

The runner looks for a large change in mean frame time, comparing high to low. It flags at least twice the pixel-count ratio or a candidate ratio at least twice both 1 and the stock ratio. These are review thresholds. No particular resolution is presumed faulty. A suspected change triggers a complete repeat. For a repeated slowdown the runner also compares two sets with the effect disabled when available. A shared slowdown warrants game investigation. Candidate-only changes warrant a fix review. Neither establishes causation.

Run `python -I -B tests/DisplayChecks/test_pixels.py` to check scheduling and classification with controlled data. It exercises missed internal targets, fixed and variable windows, ordinary scaling, framing changes, unstable repeats and shared versus candidate slowdowns. Real gameplay needs a game-specific harness. Exit 1 flags an observed fault for review, 2 means unverified. Keep missing evidence open.

## Glow proportions

Native ASI display runs automatically check glow proportions, including on older plans. Use the [projected effects](../../src/Native/NativeDisplay.md#projected-effects) cue. If the build has no applicable light, give the reason in `display.noGlow`. This decision is independent of `pixels` and `noPixels`.

When both `glow` and `noGlow` are absent on a native run, the stock request includes `"observeGlow": true`. Return the following `glow` object in the stock observation alongside the usual evidence. Set the tolerance from observed stock variation and pixel rounding before measuring the candidate. The runner validates the context against both stock captures, then requests the same light from the candidate. Missing context leaves the run unverified. A reviewed `display.glow` object on any loader supplies the same context directly.

```json
{
  "glow": {
    "scene": "Station", "pose": "Gate facing east", "light": "Clock lamp",
    "exposure": "locked EV 4", "phase": "steady", "contour": "half peak above background",
    "tolerance": 0.05
  }
}
```

The runner requests two sequences. For `stock`, capture `reference` and `repeat` at 16:9. For `candidate`, resize the same window through `normal` (16:9), `tall` (16:10), `wide` (48:9) and `restored` (original 16:9 size). Use the same 16:9 dimensions throughout. Keep full, unscaled client PNGs in the trial directory. Match camera, lighting, effect settings and animation cue. Include uninterrupted `focused` and the SHA-256 of `captures.json` as `capturesSha256` in the usual observation.

Write `captures.json` with the request's `trial`, observed `mode` and ordered `captures` array. The adapter measures the bounding rectangle at the chosen brightness contour in client pixels, left, top, width and height. Save the measurement method and source in the trial log. Each array item follows this example.

```json
{
  "step": "wide", "image": "wide.png", "clear": true,
  "scene": "Station", "pose": "Gate facing east", "light": "Clock lamp",
  "exposure": "locked EV 4", "phase": "steady", "contour": "half peak above background",
  "bounds": [1540, 260, 120, 80]
}
```

Set `clear` only for an isolated, settled light. The comparison checks PNG dimensions and measured width divided by height. It does not infer a halo from pixels. Inspect the full frames separately. A stable oval is valid. A candidate ratio outside the relative tolerance of the reference returns 1. Incomplete evidence, mismatched conditions and unstable stock return 2. Run `python -I -B tests/DisplayChecks/test_glow.py` for synthetic comparisons.
