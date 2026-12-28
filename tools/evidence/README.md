# Offline evidence checks

Run from the checkout with Python 3.9+. Keep captures outside the repository.
Use `python -B tools/evidence/test_check.py` to run the synthetic tests.
For fixtures only, put `--synthetic` before the subcommand and set every
`kind` to `synthetic`. The default requires `recorded`. These checks validate
the supplied records. The reviewer must verify their provenance and inspect
the linked evidence. A synthetic match never establishes gameplay or coverage.

## Wild Woods road

Run `python tools/evidence/check.py road runs.json` for new or changed camera
or road look-ahead behaviour. Use a JSON array of three records. This is
**one synthetic record** showing the fields.

```json
{
  "kind": "synthetic", "build": "test1", "fix": "candidate",
  "route": "seed7-left", "landmark": "oak", "camp": "first", "beyond": "bridge",
  "single_player": true, "size": "3200x600", "source": "synthetic-wide",
  "forced": false, "complete": true, "scenery_tick": 30, "visible": true,
  "cue_tick": 103, "spawn_ticks": [103], "continued_tick": 200
}
```

1. Record the game build, candidate hash, identical settings, deterministic
   save/seed and branch choices. Start with a measured 1920x1080 reference.
   Repeat at 1920x1200 and 3200x600, one fixed client size per local solo run.
   Use one distinct source folder per run containing the raw log, size
   measurement and reviewed screenshots. Verify the same module sequence,
   landmark, camp slot and next playable landmark in all three captures.
2. Begin continuous recording before the camp could load. At a common ordinary
   road checkpoint before camp, record the simulation tick and inspect scenery
   through both visible edges for missing modules or pop-in. Record the result
   as `visible`. Earlier loading of ordinary scenery is allowed. Preserve the
   original shots and load positions. A list of loaded modules alone is insufficient.
3. Measure the reference cue independently of the event. Select a straight
   approach where the next scheduled module is camp and the stock distance
   check drives spawning. Identify the camp entrance from the reference route.
   In each run record the first authoritative spawn interval tick at which
   the wagon reaches stock range of that same point. Use the pre-spawn
   position and the original zero-offset distance from
   `GlobalWorldGenerator.IsWagonNearNextModuleSpawnLocation`. Keep tracking that
   fixed point even if a premature spawn moves the next position. Never derive
   the cue from the patched return value or the event itself.
4. Count **every** authoritative `GlobalCampManager.SetSpawned` call for that
   boundary from recording start through the next playable landmark. Preserve
   duplicate ticks. Record an empty array for a confirmed absence. After
   normal play through camp, record the tick of actual wagon movement at the
   landmark beyond it. Tick numbers may differ between runs. Each event must
   occur exactly once on its own run's reference cue.
5. If ordinary logs lack tick detail, follow the local probe rules. A targeted
   passive observer can log simulation tick, wagon path position, stock range,
   spawn interval and pre-spawn position at `FixedUpdateNetwork`, plus the
   call above. Do not invoke spawn, change flags, restart the wagon, resize
   mid-run or reuse a driver that can force movement. Mark any intervention
   as forced. Missing samples, unverified route identity, an unreached cue
   or no continuation leave the run incomplete. Preserve any known failures.

Exit 0 means both comparisons match for all three runs. Exit 1 reports failed
observations. Exit 2 leaves invalid or incomplete evidence unverified.

## Finite screen lists

Run `python tools/evidence/check.py screens manifest.json review.json` at initial
review and on updates when a game supplies a complete independent registry.
Verify its build and source against the game, including bundles, aliases and
dynamic screens. A scene scan, observed subset or list derived from review rows
cannot establish completeness. Mark incomplete exports with `complete: false`.
Use the same game and build identifier in both files. IDs are exact,
case-sensitive strings. Preserve every entry, including duplicates.

Synthetic manifest and review examples follow.

```json
{"kind":"synthetic","build":"test1","source":"synthetic registry",
 "independent":true,"complete":true,"ids":["map","pause"]}
```

```json
{"kind":"synthetic","build":"test1","rows":[
  {"id":"pause","class":"layout","result":"unverified","evidence":"layout 1"},
  {"id":"map","class":"observed","result":"stretched","evidence":"shot 2"}
]}
```

Cite the layout source or actual reviewed capture for each row. Use
`unverified` for layout inference. Observations accept `pass`, `failed` or
`stretched` (reported as failed). Exit 0 means the inventory matches **only**.
Exit 1 reports structural errors and exit 2 indicates ineligible or unreadable
inputs. Review visual results independently. Always retain the full scene
suite on binary changes and affected checks on unchanged binaries.
