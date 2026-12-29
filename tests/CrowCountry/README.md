# Crow Country item and tip cameras

Run `pwsh -NoProfile -File tests/CrowCountry/Test-CrowCountry.ps1` with PowerShell 7.5 or later. The fixture compiles the actual callbacks against substitute game objects. It checks both opening orders, an absent item, a deliberately different closing time, component reuse and restoration of the gameplay FOV. The item owns its 0.4 s opening and 0.75 s closing times. Tips keep their zero defaults. This test does not establish which game object invokes a callback.

For a live comparison use two fresh runs with the same nonzero gameplay FOV adjustment. Hold the same pose and scene. For each menu confirm it is visible, close it, wait for the camera to settle, then check that movement works. Compare the measured gameplay FOV before and after, allowing 0.01 degree of drift. Inspect the captures.

Run `python -I -B tests/CrowCountry/compare.py captures.json --build "<game-sha256>+<fix-sha256>"`. The input object contains `kind` set to `recorded`, `build` with the matching lowercase hashes, integer `adjustment` in percent and `captures` in this order.

| Run | Steps |
| --- | --- |
| First | reference, item, play, tip, play |
| Second | reference, tip, play, item, play |

Every record includes `run` (distinct name per run), `step`, `scene` and `image` (distinct relative client PNG path). Add measured `fov` in degrees to reference and play, boolean `moved` to play and boolean `visible` to item and tip. Exit 0 means matching observations, 1 a failed observation and 2 missing or inconclusive evidence. `python -I -B tests/CrowCountry/test_compare.py` exercises the comparator with synthetic data.
