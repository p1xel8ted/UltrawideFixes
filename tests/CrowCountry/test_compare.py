"""Synthetic camera and movement observations for both Crow Country opening orders."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from CrowCountry.compare import compare


def make_fixture(directory):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))

    rows = []
    header = struct.pack(">IIBBBBB", 1600, 900, 8, 0, 0, 0, 0)
    for first, second in (("item", "tip"), ("tip", "item")):
        for step in ("reference", first, "play", second, "play"):
            image = f"crow-{len(rows)}.png"
            data = zlib.compress((b"\0" + bytes([len(rows)]) * 1600) * 900)
            (directory / image).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
                                           chunk(b"IDAT", data) + chunk(b"IEND", b""))
            row = dict(run=first + "-first", step=step, image=image, scene="Park")
            if step in ("reference", "play"):
                row["fov"] = 15
                if step == "play":
                    row["moved"] = True
            else:
                row["visible"] = True
            rows.append(row)
    return dict(kind="synthetic", build="a" * 64 + "+" + "b" * 64, adjustment=25, captures=rows)


class TestComparison(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.directory = Path(temp.name)
        cls.manifest = make_fixture(cls.directory)

    def check(self, index=0, **changes):
        rows = list(self.manifest["captures"])
        rows[index] = dict(rows[index], **changes)
        return compare(dict(self.manifest, captures=rows), self.directory, kind="synthetic")

    def test_matches(self):
        self.assertEqual(self.check(), [])

    def test_every_return(self):
        for index in [2, 4, 7, 9]:
            with self.subTest(index=index):
                self.assertTrue(self.check(index, fov=12))
                self.assertTrue(self.check(index, moved=False))
                self.assertEqual(self.check(index, fov=15.005), [])
        for index in [1, 3, 6, 8]:
            with self.subTest(index=index):
                self.assertTrue(self.check(index, visible=False))

    def test_incomplete(self):
        for index, changes in [(2, dict(moved=None)), (4, dict(fov=float("nan"))), (9, dict(fov=True)),
                               (6, dict(step="item")), (5, dict(run="item-first")), (1, dict(scene="Title")),
                               (7, dict(run="different")), (3, dict(visible=1)), (2, dict(image="crow-1.png")),
                               (3, dict(image="../external.png")), (7, dict(image="missing.png"))]:
            with self.subTest(index=index, changes=changes), self.assertRaises(ValueError):
                self.check(index, **changes)
        for change in [dict(adjustment=0), dict(build="invalid"), dict(captures=self.manifest["captures"][:-1])]:
            with self.assertRaises(ValueError):
                compare(dict(self.manifest, **change), self.directory, kind="synthetic")

    def test_wrong_origin(self):
        with self.assertRaisesRegex(ValueError, "kind"):
            compare(self.manifest, self.directory)
        with self.assertRaisesRegex(ValueError, "build mismatch"):
            compare(self.manifest, self.directory, "c" * 64 + "+" + "b" * 64, kind="synthetic")


if __name__ == "__main__":
    unittest.main()
