# Marvel vs. Capcom: Infinite

## Console and post-processing

Press **F5** to open the settings panel. These three settings default to on.

- **Allow console commands** (`EnableConsole` under `[General]`) applies on restart.
  In local play, press **~** (the backtick key on a US keyboard) to open
  the Unreal console, again to expand it and again to close it. Set this
  to 0 to leave the game's console behaviour alone.
- **Remove coloured outlines** (`DisableChromaticAberration`) and **Remove dark
  corners** (`DisableVignette`) are under `[Post-Processing]`. Both apply
  live. Turn either off to let the game control that effect again.

## Menu backgrounds

On ultrawide screens the fix fills black sides with blurred colours from the
menu. This works automatically on the main menu, stage and character selection
and the versus screen. The controls and artwork stay in the centre.

In Collection, the game's own blur and shading span the window. Where the
room ends on very wide screens, each side gets its own fill. Opening a
Library profile can reveal more of the room on one side.

## Experimental walk area

Edit `MVCI.Ultrawide.ini` beside the ASI and save during play.

```ini
[Experimental]
WideWalkArea=0
WalkAreaPercent=100
```

The wider view works with normal movement. Set `WideWalkArea=1` to let fighters
move farther apart in local Training, Versus or Arcade. Set `WalkAreaPercent`
to an integer from 0 to 100. For example, 25 uses a quarter of the extra width
beyond 16:9. At 0, or on a 16:9 or narrower window, the normal limits apply.
Resizing the window recalculates the available space. Reducing it can bring
the fighters closer together immediately.

The stage walls still limit movement. The game keeps control of attack speed,
range, damage, partner entry and scripted walls. Online Training, network
matches, replays, spectators, Fight Request, pending invitations,
unrecognized modes and unsupported camera states keep the game's limits.
The ASI logs the requested width and the effective
limit separately.

## Experimental visual interpolation

**Smooth motion in local fights** is on by default. Use F5 to change it
or set `VisualInterpolation=0` under `[Experimental]` to turn it off.
It applies in offline Versus (two players or CPU), Arcade and Training
with Fight Request off.
Online play, spectators, replays, pending invitations and other modes keep
the game's timing. Turn interpolation off to restore the game's frame
limit and VSync during a fight.

Set `BattleFPS` to `Unlimited` or a whole number from 61 to 500. Try
`120` on a 120 Hz screen or `144` on a 144 Hz screen. Set `BattleVSync=1`
to request VSync or `0` to turn it off. Changes apply when saved.
Unsupported settings use game timing. Old INIs can still use `TrainingFPS`
and `TrainingVSync` until the corresponding Battle setting is present.

The battle runs at 60 steps per second. The fix draws intermediate camera
positions, fighter movements and poses, projectile travel and moving
particles between steps. It uses shared rendering paths across the roster.
For supported GPU sparks, the game draws a preview of up to one step of
motion without advancing the next step of the particle simulation.
New particles, flashes and texture changes can still step. The
game controls hit detection, damage and the timing of attacks.

The picture can trail the fight by up to one battle step (about 17 ms).
Leave interpolation off for frame-by-frame practice. Sustained performance
below 60 FPS can still slow the fight.

## Checking the fix

Run `pwsh -File src/MVCI/build.ps1` from the checkout root. The camera fixture
checks both defaults' effective movement, five window sizes, mode transitions,
special walls and restoration after a battle step. It also checks console
ownership, both graphics controls and GPU particle timing. The D3D11 WARP
tests check the menu pixels, asymmetric room edges and graphics state. Run
`pwsh -File src/MVCI/tests/Training.ps1` separately for the Training, Versus
and Arcade pause menus, Command List, Controller Settings and Collection.

Resize the main menu, Artwork and character selection from 16:9 to ultrawide
and back. Check the title logo stays centred on black, highlighted items stay
aligned and the side blur has no readable text. Open a Library profile and
check that the wall displays stay visible as the camera moves.

Pause a local match and resize from 16:9 to ultrawide and back. The shading
should reach both edges while the options, cursor and footer stay centred.
Open Command List, go back and resume to check the menu transitions.

In Training, compare the coloured outlines on the stage windows and
brightness in the corners with each removal on and off. Check that
`r.PostProcessAAQuality` returns a value in the console and that you
can jump after closing it. Restart with the console disabled and check
the same key against the unmodified game.

For live checks use local Training with Fight Request off. Start at each
corner, switch sides and compare off, 0%, 25% and 100% while resizing.
Compare both Hadoken strengths at equal distances and opposite walls using
the opponent's life. Repeat with Active Switch, a beam super and Infinity Storm.
Check the reset, the new partner's position and the CPU's response.

For interpolation, compare the same offline fight at stock and higher
rates. Check the round clock, CPU attacks and damage, pause, rematch and
return to the menu. Inspect consecutive frames of a standing punch and
a projectile in flight. Check the attacker's hand, the projectile and
the impact particles separately. Follow detached yellow streaks across
frames that share a battle step. Compare the hit frame and damage with
interpolation off.
