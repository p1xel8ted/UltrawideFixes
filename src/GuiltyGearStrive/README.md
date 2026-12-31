# GUILTY GEAR -STRIVE-

Press F5 in the game or edit `GuiltyGearStrive.Ultrawide.ini` beside the
ASI in `RED\Binaries\Win64`. F5 or Escape closes the settings window.

```ini
[General]
SkipIntro=1
EnableConsole=1
WideWalkArea=0
WalkAreaPercent=100

[Post-Processing]
DisableChromaticAberration=1
```

`SkipIntro` skips the startup notices and logos on the next launch.

`EnableConsole` adds the Unreal console, opened with the `~` key, in menus and
offline fights. It goes away while waiting for a match, online and in replays.
Keys typed into it also reach the fight. Changes apply on the next launch.

`DisableChromaticAberration` removes the coloured fringes along edges in the 3D
view. It applies as soon as the file is saved. There is no switch for dark
corners because the game already turns that effect off itself.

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

A fight moves on by one step per frame, 60 times a second. Raising the frame
rate on its own speeds the fight up: at 120 FPS Sol walked nearly twice as far
in the same 0.65 seconds.

`VisualInterpolation=1` under `[Experimental]` keeps those 60 steps and draws
extra frames between them. The camera, fighters, projectiles and particles are
shown part of the way from the last step to the current one. The picture can be
up to one step (16.7 ms) behind the fight. The HUD and pause menu still update 60
times a second. It is off by default.

- `BattleFPS` is `Unlimited` or a whole number from 61 to 500.
- `BattleVSync=1` asks for VSync while it is running.

All three can be changed during a fight. It only runs in offline fights and
practice modes. Online play, network training, replays and any mode the fix
does not recognise keep the game's own frame rate, as do menus.

## Local checks

Run `./build.ps1` for the x64 ASI and shared native checks. Keep the Licenses
folder beside the ASI. To check settings, mode filtering, mirrored positions
and wall limits separately, run these commands here with LLVM installed.

```powershell
clang++ -std=c++17 tests.cpp -o "$env:TEMP\GGST-walk-tests.exe"
if ($LASTEXITCODE -eq 0) { & "$env:TEMP\GGST-walk-tests.exe" }
```
