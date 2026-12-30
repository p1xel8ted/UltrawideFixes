# Marvel vs. Capcom: Infinite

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

Turn on **Visual interpolation** in the F5 panel or set
`VisualInterpolation=1` under `[Experimental]`. It applies during offline
Versus (two players or CPU), Arcade and Training with Fight Request off.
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
Some effects, such as flashes and texture changes, can still step. The
game controls hit detection, damage and the timing of attacks.

The picture can trail the fight by up to one battle step (about 17 ms).
Leave interpolation off for frame-by-frame practice. Sustained performance
below 60 FPS can still slow the fight.

## Checking movement

Run `pwsh -File src/MVCI/build.ps1` from the checkout root. The camera fixture
checks both defaults' effective movement, five window sizes, mode transitions,
special walls and restoration after a battle step. Run
`pwsh -File src/MVCI/tests/Training.ps1` separately for Training menu layout.

For live checks use local Training with Fight Request off. Start at each
corner, switch sides and compare off, 0%, 25% and 100% while resizing.
Compare both Hadoken strengths at equal distances and opposite walls using
the opponent's life. Repeat with Active Switch, a beam super and Infinity Storm.
Check the reset, the new partner's position and the CPU's response.

For interpolation, compare the same offline fight at stock and higher
rates. Check the round clock, CPU attacks and damage, pause, rematch and
return to the menu. Inspect consecutive frames of a standing punch and
a projectile in flight. Check the attacker's hand, the projectile and
the impact particles separately. Compare the hit frame and damage with
interpolation off.
