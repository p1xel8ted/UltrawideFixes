# GUILTY GEAR -STRIVE-

Press F5 in the game or edit `GuiltyGearStrive.Ultrawide.ini` beside the
ASI in `RED\Binaries\Win64`. F5 or Escape closes the settings window.

```ini
[General]
SkipIntro=1
WideWalkArea=0
WalkAreaPercent=100
```

`SkipIntro` skips the startup notices and logos on the next launch.

## Experimental walk area

Set `WideWalkArea=1` for offline Arcade, Versus (CPU or local players),
Survival, Training, Tutorial, Mission and Combo. The fix also recognises
the local Team of 3 Sparring and Tutorial battles. The game may require
registration to open the Team of 3 menu.

Save the file to apply changes during a fight. The wider view works with either setting.

`WalkAreaPercent` takes a whole number from 0 to 100. At 25, fighters can use a
quarter of the extra width beyond 16:9. At 100 they can use all of it up to the
stage walls. Set either option to 0 to restore normal movement. Narrowing the
window or reducing the percentage can move both fighters inward immediately.

The fix checks the route, matchmaking flags and active battle on each movement
pass. Online matches, lobby and ranked standby, network training, replays
and unknown modes keep stock limits. If the required game code cannot be
identified, the ASI log reports that WideWalkArea is unavailable.

Only the temporary camera edges used for movement change. The game still
controls wall breaks, stage changes, move ranges and damage. Short attacks
can miss at wider distances. The first tests covered Ky's two grounded
Stun Edge variants. Other characters can have different range limits.

## Frame rate

The fix leaves the game's timing alone. In offline Training on Steam build
27491703, forcing 120 FPS nearly doubled Sol's walking distance during the
same 0.65-second input. The distance returned to normal at 60 FPS.

## Local checks

Run `./build.ps1` for the x64 ASI and shared native checks. Keep the Licenses
folder beside the ASI. To check settings, mode filtering, mirrored positions
and wall limits separately, run these commands here with LLVM installed.

```powershell
clang++ -std=c++17 tests.cpp -o "$env:TEMP\GGST-walk-tests.exe"
if ($LASTEXITCODE -eq 0) { & "$env:TEMP\GGST-walk-tests.exe" }
```
