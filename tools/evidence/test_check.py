"""Synthetic input only. Exercise the CLI with temporary files."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


class Synthetic(unittest.TestCase):
    def check(self, expected, *inputs, synthetic=True):
        with tempfile.TemporaryDirectory() as folder:
            cmd = [sys.executable, str(Path(__file__).with_name("check.py"))]
            if synthetic:
                cmd.append("--synthetic")
            cmd.append("road" if len(inputs) == 1 else "screens")
            for i, data in enumerate(inputs):
                path = Path(folder) / f"{i}.json"
                if data is not None:
                    path.write_text(data if isinstance(data, str) else json.dumps(data), encoding="utf8")
                cmd.append(str(path))
            result = subprocess.run(cmd, text=True, capture_output=True)
            self.assertEqual(result.returncode, expected, result.stderr + result.stdout)
            report = json.loads(result.stdout)
            print(self.id(), "SYNTHETIC", "exit", expected, json.dumps(report))
            if synthetic:
                self.assertEqual(report["expected_kind"], "synthetic")
            return report


# Synthetic straight road. Each position sample covers one tick, including stops.
# Observer records are separate from wagon telemetry. Keep repeated calls intact.
ROUTES = {
    "1920x1080": (90, [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, 11, 12]),
    "1920x1200": (94, [0, 1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12]),
    "3200x600": (92, [0, 1, 2, 3, 4, 4, 5, 6, 7, 8, 9, 10, 10, 11, 12]),
}
OBSERVATIONS = {
    "1920x1080": [(92, "load"), (93, "visible"), (96, "SetSpawned")],
    "1920x1200": [(97, "load"), (98, "visible"), (104, "SetSpawned")],
    "3200x600": [(92, "load"), (95, "visible"), (100, "SetSpawned")],
}


def replay(size, observations):
    start, positions = ROUTES[size]
    samples = list(enumerate(positions, start))
    # Synthetic stock range and half-second interval at 8 ticks/s, phase zero.
    camp, stock_range, interval = 10, 4, 4
    cue = next(t for t, z in samples if abs(camp - z) <= stock_range and t % interval == 0)
    oak = next(t for t, z in samples if z == 3)
    bridge = next(t for t, z in samples if z == 12 and positions[t - start - 1] < z)
    loaded = next(t for t, event in observations if event == "load")
    print("SYNTHETIC", size, "start", start, "positions", positions, "observations", observations,
          "load position", positions[loaded - start], "oak", oak, "stock cue", cue, "bridge", bridge)
    return dict(kind="synthetic", build="test1", fix="candidate", route="seed7-left",
                landmark="oak", camp="first", beyond="bridge", single_player=True, size=size,
                source="synthetic-" + size, forced=False, complete=True,
                scenery_tick=oak, visible=loaded <= oak and (oak, "visible") in observations,
                cue_tick=cue, spawn_ticks=[t for t, event in observations if event == "SetSpawned"],
                continued_tick=bridge)


class RoadNormal(Synthetic):
    def setUp(self):
        self.runs = [replay(size, OBSERVATIONS[size]) for size in ROUTES]

    def test_matched_natural_sequence_model(self):
        load_positions = []
        for size, (start, positions) in ROUTES.items():
            self.assertEqual(list(dict.fromkeys(positions)), list(range(13)))
            self.assertEqual(positions, sorted(positions))
            load = next(t for t, event in OBSERVATIONS[size] if event == "load")
            load_positions.append(positions[load - start])
        self.assertEqual(load_positions, [2, 2, 0])
        report = self.check(0, self.runs)
        self.assertEqual(report["comparison"], "match")
        self.assertEqual(set(report["runs"]), {"16:9", "16:10", "48:9"})


class RoadFailure(Synthetic):
    setUp = RoadNormal.setUp

    def test_early_repeated_missing_late_with_visible_scenery(self):
        size = "3200x600"
        *scenery, spawn = OBSERVATIONS[size]
        t, event = spawn
        for name, events in {
            "early in range but off interval": [(t - 1, event)],
            "early on interval but out of range": [(t - 4, event)],
            "repeated": [spawn, (t + 1, event)],
            "missing": [],
            "late": [(t + 1, event)],
        }.items():
            with self.subTest(name=name):
                changed = replay(size, scenery + events)
                self.assertEqual(changed, {**self.runs[2], "spawn_ticks": [tick for tick, _ in events]})
                result = self.check(1, [*self.runs[:2], changed])["runs"]["48:9"]
                self.assertEqual(result["scenery"], "pass")
                self.assertEqual(result["progression"], "failed")

    def test_invisible_reference(self):
        size = "1920x1080"
        self.runs[0] = replay(size, [obs for obs in OBSERVATIONS[size] if obs[1] != "visible"])
        self.assertEqual(self.check(1, self.runs)["runs"]["16:9"]["scenery"], "failed")

    def test_ineligible(self):
        self.check(2, self.runs[:-1])
        self.check(2, self.runs, synthetic=False)
        for key, value in dict(forced=True, complete=False, single_player=False, route="other",
                               build="test2", fix="new", landmark="other", camp="second", beyond="fork",
                               size="3200x600", source="synthetic-3200x600", cue_tick=None,
                               continued_tick=self.runs[1]["cue_tick"], visible=1, spawn_ticks=[True]).items():
            with self.subTest(key=key):
                self.check(2, [self.runs[0], {**self.runs[1], key: value}, self.runs[2]])


class ScreensNormal(Synthetic):
    def setUp(self):
        self.manifest = dict(kind="synthetic", build="test1", source="synthetic registry",
                             independent=True, complete=True, ids=["map", "pause"])
        self.review = dict(kind="synthetic", build="test1", rows=[
            {"id": "pause", "class": "layout", "result": "unverified", "evidence": "layout 1"},
            {"id": "map", "class": "observed", "result": "stretched", "evidence": "shot 2"},
        ])

    def test_match_keeps_layout_unverified_and_stretch_failed(self):
        result = self.check(0, self.manifest, self.review)
        self.assertEqual(result["inventory"], "match")
        self.assertEqual([r["status"] for r in result["visuals"]], ["unverified", "failed"])


class ScreensFailure(Synthetic):
    setUp = ScreensNormal.setUp

    def test_all_drift(self):
        self.manifest["ids"] += ["map", "shop"]
        self.review["rows"] += [self.review["rows"][0],
                                {**self.review["rows"][1], "id": "old", "class": "other"}]
        errors = self.check(1, self.manifest, self.review)["errors"]
        self.assertCountEqual(errors, ["duplicate inventory: map", "duplicate review: pause",
                                       "missing: shop", "stale: old", "rows[3]: old: invalid class"])

    def test_malformed(self):
        self.manifest["ids"] += [None, " ", " map", 5]
        self.review["rows"] += [None, {}, {"id": "map"},
                                {**self.review["rows"][0], "result": "pass"},
                                {**self.review["rows"][1], "evidence": ""}]
        self.assertEqual(len(self.check(1, self.manifest, self.review)["errors"]), 11)
        for data in ('{"ids":[],"ids":[]}', '{', [], None):
            self.check(2, data, self.review)

    def test_no_coverage(self):
        for change in (dict(ids=[]), dict(source=""), dict(complete=False), dict(independent=False),
                       dict(complete=1), dict(build="old"), dict(kind="recorded")):
            self.check(2, {**self.manifest, **change}, self.review)
        self.check(2, self.manifest, None)
        self.check(2, self.manifest, self.review, synthetic=False)


if __name__ == "__main__":
    unittest.main(verbosity=2)
