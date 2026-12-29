# Gestalt narrow rooms

Run `pwsh -NoProfile -File tests/Gestalt/Test-NarrowRooms.ps1` from the checkout
with PowerShell 7.5+ and Python 3.9+. The script compiles the current Narrow Rooms
subscription, resize and camera methods from the fix against a small model of
the game. It checks the temporary camera limits, immediate zoom reset, resize,
re-entry, missing room and missing camera paths. It also runs the synthetic
comparison tests. Harmony installation, actual gameplay and rendering still
need a recorded run.

## Record one sequence

Use the same game and fix binaries throughout. In a narrow Irkalla house, stand
at a repeatable pose in the middle of a room that fits 16:9 but is narrower
than the 32:9 view. Count physical visits from 1. Ignore the internal camera
refresh when counting visits. Take uncropped PNGs of the measured client area.
Let the camera settle, check that the player can move, then return to the
same pose and let the camera settle again before each capture.

| Step | Client example | Narrow Rooms | Visit |
| --- | --- | --- | --- |
| reference | 1600×900 | Show Outside | 1 |
| zoom1 | 3200×600 | Zoom In | 1 |
| before1 | 3200×600 | Show Outside | 1 |
| zoom2 | 3200×900 | Zoom In | 1 |
| before2 | 3200×900 | Show Outside | 1 |
| return2 | 3200×900 | Show Outside | 2 |
| return1 | 3200×600 | Show Outside | 3 |

Stay inside through both switches. Resize between the pairs. Exit and return
at 32:9, resize back to 48:9, then exit and return again. Use identical
dimensions at each repeated aspect. Keep every image, including a stale
view before walking through a door. Inspect the images and preserve the
measurement log alongside them outside the repository.

## Compare

Save a JSON object with `kind` set to `recorded`, `build` set to the two
lowercase SHA-256 digests of the tested game and fix binaries joined with
`+`, and `captures` containing seven ordered records following this example.

```json
{
  "step": "before1", "image": "before1.png",
  "scene": "Fallen Irkalla - Prologue", "room": "house-3",
  "bounds": [7, 27], "pose": [17, 1], "mode": "Show Outside",
  "height": 9, "center": 17, "settled": true, "moved": true, "entry": 1
}
```

Use a distinct relative PNG path under the JSON file's folder. Record the
scene, room ID, original left and right bounds, player x/y, visible world
height (twice orthographic size) and camera centre x. Use consistent world
units and measurement precision. The comparator requires matching bounds
and pose, and allows 0.01 unit of height or centre drift. It compares the
measurements and checks PNG dimensions and structure. It cannot derive
camera coordinates or movement from the pixels.

```powershell
python -I -B tests/Gestalt/compare.py <gestalt.json> --build "<game-sha256>+<fix-sha256>"
```

Exit 0 indicates matching observations, 1 a measured failure and 2 an
unverified run. Omitting `--build` checks the recorded sequence without
comparing its build against an external candidate.
