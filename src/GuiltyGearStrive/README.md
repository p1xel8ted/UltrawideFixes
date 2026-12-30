# GUILTY GEAR -STRIVE-

Edit `GuiltyGearStrive.Ultrawide.ini` beside the ASI in `RED\Binaries\Win64`.

```ini
[General]
SkipIntro=1
WideWalkArea=0
WalkAreaPercent=100
```

`SkipIntro` skips the startup notices and logos on the next launch.

## Experimental walk area

Start offline, open Training from the main menu and set `WideWalkArea=1`.
Save the file to apply changes during a fight. The wider view works with either setting.

`WalkAreaPercent` takes a whole number from 0 to 100. At 25, fighters can use a
quarter of the extra width beyond 16:9. At 100 they can use all of it up to the
stage walls. Set either option to 0 to restore normal movement. Narrowing the
window or reducing the percentage can move both fighters inward immediately.

The fix checks the current and previous mode, network availability and active
battle on each movement pass. Other routes, including lobby training, online
matches and replays, keep stock limits. If the required game code cannot be
identified, check the ASI log for `WideWalkArea unavailable`.

Only the temporary camera edges used for movement change. The game still
controls wall breaks, stage changes, move ranges and damage. Short attacks
can miss at wider distances. The first tests covered Ky's two grounded
Stun Edge variants. Other characters can have different range limits.

## Local checks

Run `./build.ps1` for the x64 ASI and shared native checks. Keep the Licenses
folder beside the ASI. To check settings, mode filtering, mirrored positions
and wall limits separately, run these commands here with LLVM installed.

```powershell
clang++ -std=c++17 tests.cpp -o "$env:TEMP\GGST-walk-tests.exe"
if ($LASTEXITCODE -eq 0) { & "$env:TEMP\GGST-walk-tests.exe" }
```
