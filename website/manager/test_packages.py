import contextlib
import io
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import packages


class Packages(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        self.game, self.backups, self.dep, self.mod = [root / d for d in ("game", "backup", "dep", "mod")]
        self.plugin = "BepInEx/plugins/Example/Main.dll"
        for folder, name, content in ((self.game, "game.exe", "untouched"),
                                      (self.game, self.plugin, "old"),
                                      (self.dep, "BepInEx/plugins/API.dll", "api"),
                                      (self.mod, self.plugin, "new")):
            target = folder / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text(content)
        self.enterContext(contextlib.redirect_stdout(io.StringIO()))

    def run_manager(self, *folders, **kwargs):
        return packages.manage(self.game, self.backups, folders, **kwargs)

    def test_preview_apply_restore(self):
        self.run_manager(self.dep, self.mod)
        self.assertFalse(self.backups.exists())
        self.assertEqual((self.game / self.plugin).read_text(), "old")
        backup = self.run_manager(self.dep, self.mod, apply=True)
        self.assertEqual((self.game / self.plugin).read_text(), "new")
        self.assertEqual((self.game / "BepInEx/plugins/API.dll").read_text(), "api")
        self.assertFalse((backup / "files/game.exe").exists())
        self.run_manager(restore=backup, apply=True)
        self.assertEqual((self.game / self.plugin).read_text(), "old")
        self.assertEqual((self.game / "game.exe").read_text(), "untouched")
        (backup / "files" / self.plugin).write_text("changed")
        with self.assertRaises(ValueError):
            self.run_manager(restore=backup, apply=True)

    def test_fail_closed(self):
        with self.assertRaises(ValueError):
            self.run_manager(self.mod, self.mod, apply=True)
        (self.mod / "game.exe").write_text("forbidden")
        with self.assertRaises(ValueError):
            self.run_manager(self.mod, apply=True)
        for path in ["../bad.Ultrawide.asi", "BepInEx/plugins/../game.dll", "Mods/NUL.dll", "C:/mods/mod.dll"]:
            with self.assertRaises(ValueError):
                packages.checked(self.game, path)
        self.assertFalse(self.backups.exists())

    def test_rollback(self):
        replace = packages.replace
        for order in ((self.dep, self.mod), (self.mod, self.dep)):
            def fail_second(src, dest, checksum):
                if src.is_relative_to(order[1]):
                    raise OSError("Locked file")
                replace(src, dest, checksum)
            with patch("packages.replace", side_effect=fail_second):
                with self.assertRaises(OSError):
                    self.run_manager(*order, apply=True)
            self.assertFalse((self.game / "BepInEx/plugins/API.dll").exists())
            self.assertEqual((self.game / self.plugin).read_text(), "old")
