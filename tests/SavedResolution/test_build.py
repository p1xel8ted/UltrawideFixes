"""Exercise automatic menu checks with the real build target and isolated SDK projects."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
REMAP = """int w = PlayerPrefs.GetInt("Width", 0);
        int h = PlayerPrefs.GetInt("Height", 0);
        i = Array.FindIndex(resolutions, r => r.width == w && r.height == h);"""
MENU = """using System;
class VideoOptions {
    Resolution[] resolutions = Array.Empty<Resolution>();
    Dropdown resolutionDropdown = new Dropdown();
    void Apply(int index) {
        var mode = resolutions[index];
        PlayerPrefs.SetInt("ResolutionIndex", index);
        PlayerPrefs.SetInt("Width", mode.width);
        PlayerPrefs.SetInt("Height", mode.height);
        Screen.SetResolution(mode.width, mode.height, false);
    }
    void Restore() {
        if (resolutions.Length == 0) { return; }
        int i = PlayerPrefs.GetInt("ResolutionIndex", 0);
        REMAP
        if (i < 0 || i >= resolutions.Length) { i = 0; }
        resolutionDropdown.SetValueWithoutNotify(i);
        Apply(i);
    }
}"""
STUBS = """
struct Resolution { public int width => 0; public int height => 0; }
class Dropdown { public void SetValueWithoutNotify(int i) {} }
class PlayerPrefs {
    public static int GetInt(string key, int fallback) => fallback;
    public static void SetInt(string key, int value) {}
}
class Screen { public static void SetResolution(int w, int h, bool fullscreen) {} }
"""


class SavedResolutionBuild(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="Menu build ")
        self.addCleanup(temp.cleanup)
        root = Path(temp.name).resolve()
        self.src = root / "src"
        self.project = self.src / "Demo/Demo"
        self.project.mkdir(parents=True)
        shutil.copytree(ROOT / "tests", root / "tests")
        shutil.copytree(ROOT / "src/Shared", self.src / "Shared")
        shutil.copyfile(ROOT / "src/Directory.Build.targets", root / "src/Directory.Build.targets")
        sdk = subprocess.check_output(["dotnet", "--version"], cwd=root, text=True).strip()
        self.framework = "net" + sdk.split(".")[0] + ".0"
        (root / "NuGet.Config").write_text("<configuration><packageSources><clear/></packageSources></configuration>")
        (self.project / "Demo.csproj").write_text(
            f'<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>{self.framework}</TargetFramework>'
            '</PropertyGroup></Project>')
        self.game = self.project.parent / "libs/game_code/Assembly-CSharp/VideoOptions.cs"
        self.game.parent.mkdir(parents=True)
        self.fix = self.project / "Plugin.cs"
        self.fix.write_text("class Plugin {}")
        self.dll = self.project / "bin/Debug" / self.framework / "Demo.dll"

    def run_tool(self, *args, fail=False):
        result = subprocess.run(args, cwd=self.project,
                                env=dict(os.environ, NO_COLOR="1", DOTNET_CLI_TELEMETRY_OPTOUT="1"),
                                text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
        self.assertEqual(result.returncode != 0, fail, result.stdout)
        return result.stdout

    def build(self, fail=False):
        return self.run_tool("dotnet", "build", "--nologo", "-v:minimal", fail=fail)

    def prepare(self, script, *args):
        output = self.run_tool("pwsh", "-NoProfile", "-NonInteractive", "-File", script, *args)
        self.assertNotIn("Testing saved resolutions", output)
        return output

    def plan(self, project):
        path = project / "obj" / (project.name + ".saved-resolution.json")
        return json.loads(path.read_text(encoding="utf-8"))

    def test_starters_prepare_without_running(self):
        for script in ("new-fix.ps1", "Invoke-UnityChecks.ps1", "zip.target"):
            shutil.copyfile(ROOT / "src" / script, self.src / script)
        for kind in ("Mono", "IL2CPP"):
            with self.subTest(kind=kind):
                template = self.src / "_Template" / kind
                shutil.copytree(ROOT / "src/_Template" / kind, template)
                # Give the starter a detectable menu before the first reference refresh.
                (template / "__Name__/VideoOptions.cs").write_text(MENU.replace("REMAP", REMAP))
                player = self.src.parent / kind
                (player / "Player_Data/Managed").mkdir(parents=True)
                if kind == "IL2CPP":
                    (player / "GameAssembly.dll").touch()
                name = "New" + kind
                output = self.prepare(self.src / "new-fix.ps1", "-Name", name, "-Title", name, "-GamePath", player)
                self.assertIn(f"Created {kind} fix", output)
                project = self.src / name / name
                plan = self.plan(project)
                self.assertEqual((plan["state"], plan["test"]), ("registered", "AutoMenu"))
                self.assertEqual(plan["inputs"], ["VideoOptions.cs"])
                self.assertNotIn("SavedResolutionTest", (project / (name + ".csproj")).read_text())

    def test_refresh_and_missing_game_code(self):
        register = self.src.parent / "tests/SavedResolution/Register-Menus.ps1"
        self.game.write_text(MENU.replace("REMAP", REMAP))
        self.prepare(register, "-GameDir", self.project.parent)
        plan = self.plan(self.project)
        self.assertEqual((plan["state"], plan["test"]), ("registered", "AutoMenu"))
        self.assertEqual((self.project / plan["inputs"][0]).resolve(), self.game)
        self.assertIn("PASS inserted", self.build())
        self.assertEqual(self.plan(self.project)["state"], "passed")
        self.game.unlink()
        self.prepare(register, "-GameDir", self.project.parent)
        self.assertEqual(self.plan(self.project)["state"], "missing-inputs")
        self.assertIn("UW001", self.build(fail=True))
        self.assertEqual(self.plan(self.project)["state"], "missing-inputs")

    def test_multiple_owners_in_one_file(self):
        # Never accept one supported menu when a second owner restores a raw index.
        other = 'class OtherMenu { int Restore() => PlayerPrefs.GetInt("ResolutionIndex", 0); }'
        self.game.write_text(MENU.replace("REMAP", REMAP) + "\n" + other)
        output = self.build(fail=True)
        self.assertIn("UW001", output)
        self.assertNotIn("PASS inserted", output)
        self.assertEqual(self.plan(self.project)["state"], "needs-adapter")
        self.assertFalse(self.dll.exists())

    def test_patched_game_requires_both_callbacks(self):
        self.game.write_text(MENU.replace("REMAP", REMAP))
        self.fix.write_text("""
            class VideoOptions {}
            class HarmonyPatch : System.Attribute { public HarmonyPatch(System.Type type) {} }
            [HarmonyPatch(typeof(VideoOptions))] class Plugin { }
        """)
        self.assertIn("UW001", self.build(fail=True))
        self.assertEqual(self.plan(self.project)["state"], "needs-adapter")
        self.assertFalse(self.dll.exists())

    def test_serialized_selection_requires_adapter(self):
        self.game.write_text("""
            class VideoOptions {
                void Restore() { resolutionDropdown.value = settings.graphics.resolutionIndex; }
            }
        """)
        self.assertIn("UW001", self.build(fail=True))
        self.assertFalse(self.dll.exists())

    def test_new_menu_and_stale_update(self):
        self.game.write_text(MENU.replace("REMAP", REMAP))
        output = self.build()
        self.assertIn("Testing saved resolutions for AutoMenu", output)
        self.assertIn("PASS inserted", output)
        previous = self.dll.read_bytes()
        self.game.write_text(MENU.replace("REMAP", ""))
        # A refresh can change only the menu, leaving every compiled input up to date.
        self.assertIn("FAIL inserted", self.build(fail=True))
        self.fix.write_text("class UpdatedPlugin {}")
        self.assertIn("FAIL inserted", self.build(fail=True))
        candidate = self.project / "obj/Debug" / self.framework / "Demo.dll"
        self.assertNotEqual(candidate.read_bytes(), previous)
        self.assertEqual(self.dll.read_bytes(), previous)

    def test_indirect_key_with_a_list(self):
        source = MENU.replace("REMAP", REMAP).replace('"ResolutionIndex"', '"mode"')
        source = source.replace("Resolution[] resolutions = Array.Empty<Resolution>();",
                                "List<Resolution> resolutions = new();")
        source = source.replace("resolutions.Length", "resolutions.Count")
        source = source.replace("Array.FindIndex(resolutions, ", "resolutions.FindIndex(")
        self.game.write_text(source)
        self.assertIn("PASS inserted", self.build())
        self.assertEqual(self.plan(self.project)["state"], "passed")

    def test_nested_fix_without_game_code(self):
        self.game.write_text(MENU.replace("REMAP", REMAP))
        self.assertIn("PASS inserted", self.build())
        nested = self.project / "Menus/VideoOptions.cs"
        nested.parent.mkdir()
        self.game.rename(nested)
        self.game.parent.rmdir()
        self.game.parents[1].rmdir()
        self.fix.write_text(STUBS)
        output = self.build()
        self.assertIn("Testing saved resolutions for AutoMenu", output)
        self.assertIn("PASS inserted", output)

    def test_unsupported_menu_blocks_build(self):
        custom = MENU.replace("void Restore()", "int CustomRestore(int i) => i;\n    void Restore()")
        self.game.write_text(custom.replace("REMAP", "i = CustomRestore(i);"))
        self.assertIn("UW001", self.build(fail=True))
        self.assertFalse(self.dll.exists())

    def test_unrelated_and_dimensions_only(self):
        self.assertNotRegex(self.build(), "Testing saved resolutions|UW001")
        self.fix.write_text("class Plugin {} /*" + MENU + "*/")
        self.game.write_text(MENU.replace("REMAP", REMAP)
                             .replace('PlayerPrefs.SetInt("ResolutionIndex", index);', "")
                             .replace('PlayerPrefs.GetInt("ResolutionIndex", 0)', "0"))
        self.assertNotRegex(self.build(), "Testing saved resolutions|UW001")


if __name__ == "__main__":
    unittest.main(verbosity=2)
