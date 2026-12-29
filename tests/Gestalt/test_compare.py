"""Synthetic records never qualify as in-game evidence."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent))
from compare import compare


def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))


def make_fixture(directory):
    rows = []
    for index, (step, width, height, entry) in enumerate([
        ("reference", 1600, 900, 1),
        ("zoom1", 3200, 600, 1), ("before1", 3200, 600, 1),
        ("zoom2", 3200, 900, 1), ("before2", 3200, 900, 1),
        ("return2", 3200, 900, 2), ("return1", 3200, 600, 3),
    ]):
        image = step + ".png"
        header = struct.pack(">IIBBBBB", width, height, 8, 0, 0, 0, 0)
        data = zlib.compress((b"\0" + bytes([index]) * width) * height)
        (directory / image).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
                                       chunk(b"IDAT", data) + chunk(b"IEND", b""))
        zoom = step.startswith("zoom")
        rows.append(dict(step=step, image=image, scene="Irkalla test", room="house",
                         bounds=[7, 27], pose=[17, 1], center=17, settled=True, moved=True, entry=entry,
                         mode="Zoom In" if zoom else "Show Outside", height=20 * height / width if zoom else 9))
    return dict(kind="synthetic", build="a" * 64 + "+" + "b" * 64, captures=rows)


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

    def test_invalid_pixels_with_valid_chunk_crc(self):
        original = (self.directory / "reference.png").read_bytes()
        damaged = self.directory / "damaged.png"
        row = bytes(1601)
        for data in [b"bad image data", zlib.compress(row), zlib.compress(row * 901),
                     zlib.compress(b"\x05" + (row * 900)[1:]), zlib.compress(row * 900)[:-1]]:
            damaged.write_bytes(original[:33] + chunk(b"IDAT", data) + original[-12:])
            with self.subTest(size=len(data)), self.assertRaises(ValueError):
                self.check(image=damaged.name)

    def test_door_cannot_hide_stale_zoom(self):
        for n in (1, 2):
            with self.subTest(n=n):
                errors = self.check(n * 2, height=self.manifest["captures"][n * 2 - 1]["height"])
                self.assertTrue(any(f"before{n}: framing changed" in e for e in errors))

    def test_failed_observations(self):
        for index, changes in [(1, dict(height=9)), (3, dict(moved=False)), (4, dict(center=16)),
                               (5, dict(height=7)), (6, dict(center=18))]:
            with self.subTest(index=index):
                self.assertTrue(self.check(index, **changes))

    def test_unverified(self):
        for changes in [dict(settled=False), dict(entry=2), dict(room="another house"), dict(pose=[16, 1]),
                        dict(mode="Zoom In"), dict(bounds=[7, 28]), dict(height=float("nan")), dict(step="return1"),
                        dict(image="reference.png"), dict(image="zoom2.png"), dict(image="../other.png")]:
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                self.check(2, **changes)
        with self.assertRaises(OSError):
            self.check(2, image="missing.png")
        with self.assertRaisesRegex(ValueError, "kind"):
            compare(self.manifest, self.directory)
        with self.assertRaisesRegex(ValueError, "build mismatch"):
            compare(self.manifest, self.directory, "c" * 64 + "+" + "b" * 64, kind="synthetic")


if __name__ == "__main__":
    unittest.main()
