"""Read-only checks against temporary stand-ins. No game or DLL is loaded."""
import hashlib
import io
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).parent))
import loader_inventory as inventory

CONTROLLERS = ("DInput.Dll", "XInput1_1.DLL", "XInput1_2.dll", "XInput9_1_0.Dll", "XInputUAP.dLL")
ADDED = CONTROLLERS + ("D3D10.DLL", "D3d12.DlL", "XInput1_4.dLL", "OpenGL32.Dll", "D3d8.DLL", "DDraw.dll")


class LoaderInventory(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory(prefix="private loader test ")
        self.addCleanup(work.cleanup)
        self.folder = Path(work.name)
        self.exe = self.folder / "game.exe"
        self.exe.write_bytes(b"game")
        self.loader = b"reviewed loader"
        self.digest = hashlib.sha256(self.loader).hexdigest()
        self.pin = f"version.dll={self.digest}"
        (self.folder / "version.dll").write_bytes(self.loader)

    def run_cli(self, *pins, code=0):
        cmd = [sys.executable, "-I", "-B", inventory.__file__, self.exe]
        for value in pins:
            cmd.extend(["--loader", value])
        result = subprocess.run(cmd, capture_output=True, text=True)
        self.assertEqual(result.returncode, code, result.stderr)
        self.assertNotIn(str(self.folder), result.stdout + result.stderr)
        return result.stdout

    def test_native_and_disk_names_match(self):
        header = (Path(__file__).parents[1] / "NativeLog.h").read_text(encoding="utf-8")
        table = re.search(r"loaders\[\]\s*=\s*\{([^}]+)\}", header)
        self.assertIsNotNone(table)
        self.assertTrue(inventory.PROXIES.issuperset(name.lower() for name in CONTROLLERS))
        self.assertCountEqual(re.findall(r'"([^"]+)"', table[1].lower()), inventory.PROXIES)

    def test_missing_baseline_still_lists_names_without_trusting_installed_bytes(self):
        (self.folder / "D3D8.dll").write_bytes(self.loader)
        (self.folder / "D3D10.DLL").write_bytes(self.loader)
        self.assertEqual(self.run_cli().splitlines(), [
            "UNVERIFIED loader baseline unavailable",
            "UNKNOWN D3D10.DLL (no reviewed bytes)",
            "UNKNOWN D3D8.dll (no reviewed bytes)",
            "UNKNOWN version.dll (no reviewed bytes)",
        ])

    def test_mixed_case_reviewed_changed_unapproved_and_extra(self):
        def check(*pins):
            before = self.snapshot()
            lines = self.run_cli(*pins).splitlines()
            self.assertEqual(self.snapshot(), before)
            return set(lines) - {"OK version.dll"}

        pins = [f"{name.swapcase()}={self.digest}" for name in ADDED]
        self.assertEqual(check(self.pin, *pins), {f"MISSING {name.lower()}" for name in ADDED})
        for name in ADDED:
            (self.folder / name).write_bytes(self.loader)
        self.assertEqual(check(self.pin, *pins), {f"OK {name}" for name in ADDED})
        self.assertEqual(check(self.pin), {f"EXTRA {name} (matches reviewed loader bytes)" for name in ADDED})
        for name in ADDED:
            (self.folder / name).write_bytes(b"changed")
        self.assertEqual(check(self.pin, *pins), {f"DIFFERENT {name}" for name in ADDED})
        self.assertEqual(check(self.pin), {f"UNKNOWN {name} (different bytes)" for name in ADDED})

    def snapshot(self):
        return {p: (p.stat().st_mtime_ns, p.read_bytes()) for p in self.folder.rglob("*") if p.is_file()}

    def test_dual_proxy_and_unrelated_dxgi(self):
        (self.folder / "wininet.dll").write_bytes(self.loader)
        (self.folder / "dxgi.dll").write_bytes(b"unversioned wrapper")
        source = self.folder / "reviewed copy.dll"
        source.write_bytes(self.loader)
        output = self.run_cli(f"Version.DLL={self.digest.upper()}", f"wininet.dll=@{source}")
        self.assertEqual(set(output.splitlines()), {
            "OK version.dll", "OK wininet.dll", "UNKNOWN dxgi.dll (different bytes)"
        })

    def test_extra_copy_reported_once_preserves_every_file(self):
        (self.folder / "winhttp.dll").write_bytes(self.loader)
        (self.folder / "D3D11.DLL").write_bytes(self.loader)
        (self.folder / "other.dll").write_bytes(self.loader)
        (self.folder / "sub").mkdir()
        (self.folder / "sub" / "dxgi.dll").write_bytes(self.loader)

        before = self.snapshot()
        output = self.run_cli(self.pin, f"winhttp.dll={self.digest}")
        self.assertEqual(self.snapshot(), before)
        self.assertEqual(output.count("EXTRA"), 1)
        self.assertIn("EXTRA D3D11.DLL", output)
        self.assertNotIn("other.dll", output)
        self.assertNotIn("dxgi.dll", output)

    def test_missing_and_different_approved_files(self):
        output = self.run_cli("version.dll=" + "1" * 64, f"winmm.dll={self.digest}")
        self.assertIn("DIFFERENT version.dll", output)
        self.assertIn("MISSING winmm.dll", output)
        self.assertNotIn("EXTRA", output)

    def test_unreadable_proxy_is_unknown_and_irrelevant_dll_is_never_opened(self):
        (self.folder / "dxgi.dll").write_bytes(self.loader)
        (self.folder / "other.dll").write_bytes(self.loader)
        opened = set()
        original = Path.open

        def guarded(path, *args, **kwargs):
            opened.add(path.name)
            if path.name == "dxgi.dll":
                raise PermissionError(str(path))
            return original(path, *args, **kwargs)

        with patch.object(Path, "open", guarded), redirect_stdout(io.StringIO()) as capture:
            inventory.main([str(self.exe), "--loader", self.pin])
        self.assertEqual(opened, {"version.dll", "dxgi.dll"})
        self.assertIn("UNKNOWN dxgi.dll", capture.getvalue())
        self.assertNotIn(str(self.folder), capture.getvalue())
        self.assertNotIn("EXTRA", capture.getvalue())

    def test_unreadable_reference_and_non_file_are_unknown(self):
        (self.folder / "dxgi.dll").mkdir()
        output = self.run_cli(f"version.dll=@{self.folder / 'absent.dll'}")
        self.assertIn("UNKNOWN version.dll", output)
        self.assertIn("UNKNOWN dxgi.dll", output)
        self.assertNotIn("EXTRA", output)

    @unittest.skipUnless(sys.platform == "win32", "Windows file locking")
    def test_locked_proxy_does_not_block_other_results(self):
        import msvcrt
        proxy = self.folder / "dxgi.dll"
        proxy.write_bytes(self.loader)
        with proxy.open("r+b") as stream:
            msvcrt.locking(stream.fileno(), msvcrt.LK_NBLCK, 1)
            try:
                output = self.run_cli(self.pin)
            finally:
                msvcrt.locking(stream.fileno(), msvcrt.LK_UNLCK, 1)
        self.assertIn("OK version.dll", output)
        self.assertIn("UNKNOWN dxgi.dll", output)
        self.assertNotIn("EXTRA", output)
        self.assertEqual(proxy.read_bytes(), self.loader)

    def test_change_during_hash_is_unknown(self):
        proxy = self.folder / "dxgi.dll"
        proxy.write_bytes(self.loader)
        original = hashlib.file_digest

        def changed(stream, algorithm):
            result = original(stream, algorithm)
            if stream.name == str(proxy):
                proxy.write_bytes(b"replacement")
            return result

        with patch.object(hashlib, "file_digest", changed), redirect_stdout(io.StringIO()) as capture:
            inventory.main([str(self.exe), "--loader", self.pin])
        self.assertIn("UNKNOWN dxgi.dll", capture.getvalue())
        self.assertNotIn("EXTRA", capture.getvalue())

    def test_link_is_skipped(self):
        try:
            (self.folder / "dxgi.dll").symlink_to(self.folder / "version.dll")
        except OSError as exc:
            self.skipTest(f"Cannot create a symlink here ({exc.errno})")
        output = self.run_cli(self.pin)
        self.assertIn("UNKNOWN dxgi.dll", output)
        self.assertNotIn("EXTRA", output)

    def test_invalid_pins(self):
        for value in (f"{self.folder / 'version.dll'}={self.digest}", "version.dll=a", "custom.dll=" + self.digest,
                      "version.dll=@", self.pin.upper()):
            with self.subTest(pin=value):
                self.run_cli(self.pin, value, code=2)


if __name__ == "__main__":
    unittest.main()
