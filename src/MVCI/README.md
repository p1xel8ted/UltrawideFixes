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
matches, replays, spectators, unrecognized modes and unsupported camera states
keep the game's limits. The ASI logs the requested width and the effective
limit separately.

## Experimental visual interpolation

In offline Training, set `VisualInterpolation=1` under `[Experimental]`.
Save during play to apply. Set it back to `0` to restore the game's frame
limit and VSync. Other modes, including network Training, spectators and
replays, keep their normal timing.

Set `TrainingFPS` to `Unlimited` or a whole number from 61 to 500. Try
`120` on a 120 Hz screen or `144` on a 144 Hz screen. Set `TrainingVSync=1`
to request VSync or `0` to turn it off. Unsupported settings use game timing.

The battle runs at 60 steps per second. The fix draws fighter positions
and camera movement between steps. It leaves hit detection, individual
animation poses and projectile positions to the game. This can display a
fighter up to one battle step behind the simulation. Use the default off
setting for frame-by-frame practice. Sustained performance below 60 FPS
can still slow the fight.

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
