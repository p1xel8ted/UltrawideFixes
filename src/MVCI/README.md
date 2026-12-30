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
