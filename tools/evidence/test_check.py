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


class RoadNormal(Synthetic):
    def setUp(self):
        self.runs = [
            dict(kind="synthetic", build="test1", fix="candidate", route="seed7-left",
                 landmark="oak", camp="first", beyond="bridge", single_player=True, size=size,
                 source="synthetic-" + size, forced=False, complete=True,
                 scenery_tick=30, visible=True, cue_tick=t, spawn_ticks=[t], continued_tick=200)
            for size, t in zip(("1920x1080", "1920x1200", "3200x600"), (100, 105, 103))
        ]

    def test_matched_natural_sequence_model(self):
        report = self.check(0, self.runs)
        self.assertEqual(report["comparison"], "match")
        self.assertEqual(set(report["runs"]), {"16:9", "16:10", "48:9"})


class RoadFailure(Synthetic):
    setUp = RoadNormal.setUp

    def test_early_repeated_missing_late_with_visible_scenery(self):
        for events in ([99], [103, 104], [], [107]):
            self.runs[2]["spawn_ticks"] = events
            result = self.check(1, self.runs)["runs"]["48:9"]
            self.assertEqual(result["scenery"], "pass")
            self.assertEqual(result["progression"], "failed")

    def test_invisible_reference(self):
        self.runs[0]["visible"] = False
        self.assertEqual(self.check(1, self.runs)["runs"]["16:9"]["scenery"], "failed")

    def test_ineligible(self):
        self.check(2, self.runs[:-1])
        self.check(2, self.runs, synthetic=False)
        for key, value in dict(forced=True, complete=False, single_player=False, route="other",
                               build="test2", fix="new", landmark="other", camp="second", beyond="fork",
                               size="3200x600", source="synthetic-3200x600", cue_tick=None,
                               continued_tick=105, visible=1, spawn_ticks=[True]).items():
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
