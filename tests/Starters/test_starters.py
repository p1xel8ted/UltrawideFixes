"""Run the Unity starter against disposable installations on Windows."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
import xml.etree.ElementTree as ET


SRC = Path(__file__).resolve().parents[2] / "src"


class StarterTests(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)
        self.script = shutil.copy(SRC / "new-fix.ps1", self.root)
        shutil.copy(SRC / "zip.target", self.root)
        for kind in ("Mono", "IL2CPP"):
            shutil.copytree(SRC / "_Template" / kind, self.root / "_Template" / kind)

    def generate(self, kind, failure=None):
        game = self.root / kind / "Fish & Chips"
        data = game / "Salt & Vinegar_Data"
        data.mkdir(parents=True, exist_ok=True)
        if kind == "IL2CPP":
            (game / "GameAssembly.dll").touch()
        name = "Sample" + kind + (failure or "")
        dest = self.root / name
        env = os.environ.copy()
        if failure:
            # Delegate all other commands to the real SDK, including listing an empty solution.
            match = "%1" if failure == "new" else "%3"
            target = "add" if failure == "empty" else failure
            code = 0 if failure == "empty" else 42
            (self.root / "dotnet.cmd").write_text(
                f'@echo off\nif "{match}"=="{target}" exit /b {code}\n'
                f'"{shutil.which("dotnet.exe")}" %*\n', encoding="utf-8")
            env["PATH"] = str(self.root) + os.pathsep + env["PATH"]
        result = subprocess.run(
            ["pwsh", "-NoProfile", "-File", self.script, "-Name", name,
             "-Title", "Fish & Chips", "-GamePath", game],
            cwd=self.root, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        return result, dest, game, data

    def test_paths_and_solution(self):
        for kind in ("Mono", "IL2CPP"):
            with self.subTest(kind=kind):
                result, dest, game, data = self.generate(kind)
                self.assertEqual(result.returncode, 0, result.stdout)
                self.assertIn(f"Created {kind} fix", result.stdout)
                name = dest.name
                project = dest / name / f"{name}.csproj"
                self.assertEqual(ET.parse(project).findtext(".//Product"), "Fish and Chips Ultra-Wide")
                self.assertIn("Fish & Chips Ultra-Wide", project.with_name("Plugin.cs").read_text())
                props = ET.parse(project.with_name("Environment.props"))
                self.assertEqual(props.findtext(".//GamePath"), str(game))
                self.assertEqual(props.findtext(".//GameFolderName"), game.name)
                prop = "ManagedPath" if kind == "Mono" else "InteropPath"
                expected = data / "Managed" if kind == "Mono" else game / "BepInEx" / "interop"
                evaluated = subprocess.check_output(
                    ["dotnet", "msbuild", project, "-nologo", f"-getProperty:{prop}"], text=True)
                self.assertEqual(evaluated.strip(), str(expected))
                listed = subprocess.check_output(["dotnet", "sln", f"{name}.sln", "list"], cwd=dest, text=True)
                self.assertIn(str(project.relative_to(dest)), listed.splitlines())

    def test_incomplete_solution(self):
        for kind in ("Mono", "IL2CPP"):
            for failure in ("new", "add", "list", "empty"):
                with self.subTest(kind=kind, failure=failure):
                    result, *_ = self.generate(kind, failure)
                    self.assertNotEqual(result.returncode, 0, result.stdout)
                    self.assertNotIn("Created ", result.stdout)
                    self.assertIn("Incomplete starter", result.stdout)
                    self.assertRegex(result.stdout, "missing" if failure == "empty" else r"\b42\b")

    def test_bad_xml_and_existing_folder(self):
        for kind in ("Mono", "IL2CPP"):
            with self.subTest(kind=kind):
                template = self.root / "_Template" / kind / "__Name__" / "__Name__.csproj"
                template.write_text(template.read_text().replace(
                    "</PropertyGroup>", r"<GamePath>C:\Fish & Chips</GamePath></PropertyGroup>", 1))
                result, dest, *_ = self.generate(kind)
                self.assertNotEqual(result.returncode, 0, result.stdout)
                self.assertNotIn("Created ", result.stdout)
                self.assertIn("XML", result.stdout)
                marker = dest / "keep.txt"
                marker.write_text("keep")
                before = {p: p.read_bytes() for p in dest.rglob("*") if p.is_file()}
                retry, *_ = self.generate(kind)
                self.assertNotEqual(retry.returncode, 0)
                self.assertIn("already exists", retry.stdout)
                self.assertEqual(before, {p: p.read_bytes() for p in dest.rglob("*") if p.is_file()})


if __name__ == "__main__":
    unittest.main()
