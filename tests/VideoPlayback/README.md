# Movie framing and playback buffers

The display runner checks every new fix and update for movie layout changes, even when timing is unaffected. Discovered playback cases always require picture evidence, including on reuse. Managed builds with detected video hooks run synthetic controls before deployment. The display runner checks actual measurements from the game's adapter. A build alone cannot verify what players see.

Run from the repository root with PowerShell 7.5 or later. No game is launched.

```powershell
$test = 'tests/VideoPlayback/Test-VideoPlayback.ps1'
pwsh -NoProfile -File $test
pwsh -NoProfile -File $test -Game Constance -Discover
pwsh -NoProfile -File $test -Game Constance
pwsh -NoProfile -File $test -Game Constance -Evidence $record -Build $build
pwsh -NoProfile -File $test -SelfTest
```

The default run checks Constance, Arkham Horror Mother's Embrace, Bye Sweet Carole and Tiny Terry's Turbo Trip. The source checks compile each current `VideoPlayer.Play` prefix body with simulated Unity objects. The fixture supplies current resolution to Constance and Arkham, native display size to Carole and selected resolution to Terry. Other display settings and the window deliberately differ.

The checks exercise first play and replay, matching dimensions, width alone, taller and shorter targets at the same width, both axes, a camera target and an absent texture. Constance also checks its `video_Desc` exception. Bye Sweet Carole checks that its embedded `Tutorial` and `Tutorial 1` textures stay at 1920×1080. A stale buffer fails the isolated check even if another component later corrects it. `-SelfTest` exercises a good synthetic prefix, five deliberately broken variants and a wrong sizing source.

`-Game` accepts a folder name under `src`. `-Discover` returns JSON for automation. It recognizes direct C# Harmony Play hooks that refer to a target texture or resize. New candidates remain unclassified until the evidence run checks both the callback and real observations. For the original four, the evidence run compares observations separately.

Without a direct buffer hook, a Unity `VideoAspectRatio` reference or recognized native movie layout such as `FullscreenVideo` schedules a picture check. Review indirect helpers and custom players too. Use `"playback": "picture"` in the display plan for an otherwise undetected movie layout. This cannot override a direct hook. For an unsupported buffer implementation, supply its callback and controls. A picture result alone covers only the displayed movie.

Exit 0 means passed or explicitly inapplicable. Exit 1 flags a failed assertion. Exit 2 indicates incomplete or unsupported evidence, including a missing known hook, unclassified callback alone or stale recording. Discovery alone reports applicability and status without executing the hook.

## Playback observations

Record the full-screen owner's requested size independently before playback. Capture the target before the call, on the first and last visible frames, and verify frame proportions and return to gameplay. Use a different, deliberately fixed-size player as the control. The fixture cannot establish live ownership, image shape or transitions.

Supply a JSON object with these fields.

| Field | Value |
| --- | --- |
| `game` | Exact folder name under `src` |
| `sourceSha256` | Lowercase source hash from discovery. Verify it against the tested files. For multiple files, hash sorted lines of relative path, space and lowercase file hash joined by LF with no trailing newline. |
| `build` | Lowercase SHA-256 of the game binary, a literal `+`, then lowercase SHA-256 of the fix binary. Pass this independently as `-Build`. |
| `owner` | Identified full-screen sizing component and source of the request |
| `correctionOwner` | Only if another component demonstrably corrects a stale height before the first frame. Name it and cite the trace in the height case proof. The prefix failure stays in the results. |
| `observations` | One row per case below |

Each observation includes `case`, `player`, four positive integer pairs `requested`, `before`, `first`, `last` in width and height order, booleans `proportional` and `returned`, and `proof` pointing to a nonempty trace or capture relative to the JSON folder. The comparison checks the recorded measurements and file presence. Review the referenced footage or trace to confirm the observations.

| Case | Start | Expected first and last frames |
| --- | --- | --- |
| `matching` | Matches the requested size | Unchanged |
| `width` | Only width differs | Requested size |
| `height` | 1920×1080 with a 1920×1200 request | 1920×1200 |
| `fixed` | Different from the full-screen request, using Constance's `video_Desc` or another game's fixed player | Unchanged |

## Measuring the picture

The playback request includes `picture: true`. Add a `picture` object to each full-screen observation above. Leave the fixed player unchanged. If the request has `pictureOnly: true`, supply just one observation with `case: "picture"`, `player`, `proof`, `proportional`, `returned` and `picture`. No buffer sizes are needed for this case.

Use the full decoded picture in square pixels, including any black borders encoded in the movie. Record the first and last visible frames and every presented frame through a dark-to-bright transition or scene change. Give the inclusive transition range in presentation order, with at least three consecutive frames. Include additional samples in increasing order. Use the same clip throughout each observation. Capture actual bounds independently of the expected fit. If measurements are unavailable, leave the comparison unverified.

Example for a three-frame test sequence

```json
{
  "source": [1920, 1080],
  "transition": [20, 22],
  "frames": [
    {"index":20, "viewport":[0,0,3440,1440], "sampled":[0,0,1920,1080], "drawn":[440,0,2560,1440], "clip":[0,0,3440,1440]},
    {"index":21, "viewport":[0,0,3440,1440], "sampled":[0,0,1920,1080], "drawn":[440,0,2560,1440], "clip":[0,0,3440,1440]},
    {"index":22, "viewport":[0,0,3440,1440], "sampled":[0,0,1920,1080], "drawn":[440,0,2560,1440], "clip":[0,0,3440,1440]}
  ]
}
```

Rectangles use `[left, top, width, height]`. Measure `sampled` in source pixels before drawing. Measure the available full-screen `viewport`, the movie's destination before clipping (`drawn`) and the effective visible bounds after all parent masks (`clip`) in the same output pixels. Use the current viewport after a resize. Exclude decorative backing from the movie bounds.

The check expects the whole source, fitted proportionally and centred as large as possible. It allows one output pixel of edge rounding. A middle frame drawn at `[120,-180,3200,1800]` fails even if the texture size never changes. Missing samples, incomplete transition coverage and older records without measurements are unverified. Inspect the proof separately for the scene, black margins and content outside the recorded frames.
