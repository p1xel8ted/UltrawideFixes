"""Exercise the configured Unity toolchain in an isolated checkout. No game or live deployment."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from xml.etree import ElementTree

SRC = Path(__file__).resolve().parents[1] / "src"


@unittest.skipUnless(os.name == "nt", "Windows fix workflow")
class UnityChecks(unittest.TestCase):
    def setUp(self):
        tools = subprocess.run(["git", "-C", SRC, "config", "--local", "--get", "ultrawide.ghidraTools"],
                               capture_output=True, text=True).stdout.strip()
        if not tools:
            self.skipTest("No local Unity checks configured")
        temp = tempfile.TemporaryDirectory(prefix="Unity checks ")
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.src = self.root / "src"
        self.src.mkdir()
        for name in ("new-fix.ps1", "Invoke-UnityChecks.ps1", "update-game-code.ps1", "zip.target",
                     "Directory.Build.targets"):
            shutil.copyfile(SRC / name, self.src / name)
        for name in ("_Template", "Interop", "Shared"):
            if (SRC / name).exists():
                shutil.copytree(SRC / name, self.src / name)
        if (SRC / "Directory.Build.props").exists():
            shutil.copyfile(SRC / "Directory.Build.props", self.src / "Directory.Build.props")
        self.run_tool("git", "init", "-q")
        self.run_tool("git", "config", "--local", "ultrawide.ghidraTools", tools)
        self.game = self.root / "Game Files"
        self.stop = self.root / "StopBeforeStrip.ps1"
        self.stop.write_text("throw 'Reached strip boundary'")
        self.local = self.root / "local"
        self.local.mkdir()

    def run_tool(self, *args, fail=False):
        result = subprocess.run(args, text=True, stderr=subprocess.STDOUT, stdout=subprocess.PIPE,
                                cwd=self.root, timeout=180, env=dict(os.environ, NO_COLOR="1",
                                LOCALAPPDATA=str(self.root / "local"), DOTNET_CLI_TELEMETRY_OPTOUT="1"))
        self.assertEqual(result.returncode != 0, fail, result.stdout)
        return result.stdout

    def powershell(self, script, *args, **kw):
        return self.run_tool("pwsh", "-NoProfile", "-NonInteractive", "-File", self.src / script, *args, **kw)

    def starter(self, path, kind):
        log = self.powershell("new-fix.ps1", "-Name", "TestFix", "-Title", "Test Fix", "-GamePath", path)
        self.assertIn("Created " + kind + " fix", log)
        self.assertIn("unreadable Unity scene entries", log)
        self.assertEqual("Generic method table checks passed" in log, kind == "IL2CPP")
        self.assertEqual(len(list(self.local.rglob("Scenes.txt"))), 1)
        self.assertEqual(len(list(self.local.rglob("Inspector.txt"))), int(kind == "IL2CPP"))
        return self.src / "TestFix/TestFix/TestFix.csproj"

    def prepare(self, project, *args, **kw):
        # Exercise the automatic target before compilation, without copying output to a player.
        return self.run_tool("dotnet", "msbuild", project, "-nologo", "-nr:false", "-t:PrepareForBuild",
                             "-p:OutputPath=bin", *args, **kw)

    def test_players_and_rebuild(self):
        for stem in ("Alpha", "Beta"):
            metadata = self.game / (stem + "_Data/il2cpp_data/Metadata/global-metadata.dat")
            metadata.parent.mkdir(parents=True)
            metadata.touch()
            (self.game / (stem + ".exe")).touch()
        (self.game / "GameAssembly.dll").touch()
        error = self.powershell("new-fix.ps1", "-Name", "TestFix", "-Title", "Test Fix",
                                "-GamePath", self.game, fail=True)
        self.assertIn("Multiple IL2CPP data folders", error)
        self.assertFalse((self.src / "TestFix").exists())
        project = self.starter(self.game / "Beta.exe", "IL2CPP")
        props = ElementTree.parse(project.with_name("Environment.props"))
        self.assertEqual(props.findtext(".//UnityPlayer"), "Beta.exe")
        self.assertEqual(props.findtext(".//GameDataPath"), r"$(GamePath)\Beta_Data")
        self.assertIn("Beta_Data-", str(next(self.local.rglob("Scenes.txt"))))
        output = self.prepare(project)
        self.assertIn("Generic method table checks passed", output)
        self.assertIn("Beta_Data-", output)
        self.assertNotIn("Alpha_Data-", output)
        self.assertNotIn("Generic method table checks", self.prepare(project, "-p:DesignTimeBuild=true"))
        (self.game / "Beta_Data/il2cpp_data/Metadata/global-metadata.dat").unlink()
        self.assertIn("Missing", self.prepare(project, fail=True))

    def test_mono_starter_build_and_reference_refresh(self):
        managed = self.game / "Mono_Data/Managed"
        managed.mkdir(parents=True)
        project = self.starter(self.game, "Mono")
        self.assertIn("Mono_Data-", self.prepare(project))
        output = self.powershell("update-game-code.ps1", "-Game", "TestFix", "-NStrip", self.stop, fail=True)
        self.assertIn("Mono_Data-", output)
        self.assertIn("Reached strip boundary", output)
        self.assertNotIn("Generic method table checks", output)

    def test_two_storefronts_and_skip(self):
        (self.src / "NineSols").mkdir()
        script = "NineSols/update-game-code.ps1"
        shutil.copyfile(SRC / script, self.src / script)
        steam = self.game / "Steam_Data/Managed"
        other = self.game / "Other_Data/Managed"
        for path in (steam, other):
            path.mkdir(parents=True)
        for skip in (False, True):
            output = self.powershell(script, "-SteamManaged", steam, "-GamePassManaged", other,
                                    "-NStrip", self.stop, *(["-SkipGamePass"] if skip else []), fail=True)
            self.assertIn("Reached strip boundary", output)
            self.assertIn("Steam_Data-", output)
            self.assertEqual("Other_Data-" in output, not skip)


if __name__ == "__main__":
    unittest.main(verbosity=2)
