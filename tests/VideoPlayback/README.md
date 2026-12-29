# Playback buffer checks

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

`-Game` accepts a folder name under `src`. `-Discover` returns JSON for automation. It recognizes direct C# Harmony Play hooks that refer to a target texture or resize. New candidates remain unclassified until the evidence run checks both the callback and real observations. For the original four, the evidence run compares observations separately. A custom player, indirect patch or a separate sizing helper may need a project adapter. Mark playback affected in the display plan if discovery misses a relevant owner.

Exit 0 means passed or explicitly inapplicable. Exit 1 flags a failed assertion. Exit 2 indicates incomplete or unsupported evidence, including a missing known hook, unclassified callback alone or stale recording. Discovery alone reports applicability and status without executing the hook.

## Playback observations

Record the full-screen owner's requested size independently before playback. Capture the target before the call, on the first and last visible frames, and verify frame proportions and return to gameplay. Use a different, deliberately fixed-size player as the control. The fixture cannot establish live ownership, image shape or transitions.

Supply a JSON object with these fields.

| Field | Value |
| --- | --- |
| `game` | Exact folder name under `src` |
| `sourceSha256` | Lowercase hash of the hook file from discovery |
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
