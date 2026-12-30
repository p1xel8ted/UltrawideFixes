"""Exercise shipped defaults and new project settings without a running game."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

SRC = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(SRC / "Native" / "Config"))
import schema


class NativeSettings(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory(prefix="native settings ")
        self.addCleanup(folder.cleanup)
        self.project = Path(folder.name) / "ExampleGame"
        self.project.mkdir()
        self.ini = self.project / "ExampleGame.Ultrawide.ini"

    def test_new_project_and_rebuild(self):
        header = self.project / "Settings.h"

        def build():
            subprocess.run([sys.executable, "-I", "-B", schema.__file__, self.project, header], check=True)
            return header.read_text(encoding="utf-8")

        self.assertIn('GameTitle = "Example Game"', build())
        self.assertIn("Settings[] = {\n    {}\n};", header.read_text(encoding="utf-8"))
        self.ini.write_text('; Café "One" ultrawide fix\n[01. Display]\nSkipIntro=1\nName=A\\B=3\n',
                            encoding="utf-8-sig")
        first = build()
        self.assertIn('GameTitle = "Café \\"One\\""', first)
        self.assertIn('"01. Display", "SkipIntro", "Skip intro", "1", Kind::Boolean', first)
        self.assertIn('"A\\\\B=3", Kind::Text', first)
        self.ini.write_text('[Display]\nUIAspect="21.5:9"\n', encoding="utf-8")
        updated = build()
        self.assertIn('"21.5:9", Kind::Aspect, 0, 1, "Auto|16:9|21:9|32:9", false', updated)
        self.assertNotIn("SkipIntro", updated)

    def test_private_state_never_becomes_a_control(self):
        self.ini.write_text("""[99. Internal]
First Launch Done=0
Private=0
[Probe]
ScreenMode=0
[Debug]
TestWidth=1024
[Online]
Offline=1
[Display]
MonitorResolutionSet=1
; @ui hidden
LocalPath=device
WindowSize=
""")
        result = schema.generate(self.project)
        self.assertEqual(result.count("Kind::"), 1)
        self.assertIn('"WindowSize", "Window size", "", Kind::Text', result)

    def test_explicit_metadata_only_applies_to_the_next_key(self):
        result = list(schema.rows("Example", """[Gameplay]
; @ui live integer 0 100
Intensity=0
; @ui choice Normal|High
Quality=High
; @ui live decimal 0.25 2
Zoom=1.0
; @ui text
Name=1
; @ui live
SkipIntro=0
Restart=0
"""))
        self.assertIn('Kind::Integer, 0, 100, "", true', result[0])
        self.assertIn('Kind::Choice, 0, 1, "Normal|High", false', result[1])
        self.assertIn('Kind::Decimal, 0.25f, 2.0f, "", true', result[2])
        self.assertIn('Kind::Text', result[3])
        self.assertIn('true', result[4])
        self.assertIn('false', result[5])

    def test_invalid_definitions_fail_the_build(self):
        for data in ("Key=1\nKEY=0", "Key=" + "é" * 64, "; @ui choice High|Low\nKey=Unknown",
                     "; @ui integer 1 10\nKey=0", "; @ui decimal 1 2\nKey=nan",
                     "; @ui boolan\nKey=1", "MissingEquals", "UIAspect=0:9", "Aspect=21.5:9"):
            with self.subTest(data=data), self.assertRaises(ValueError):
                list(schema.rows("Example", "[Display]\n" + data))

    @unittest.skipUnless((SRC / "WarriorsAbyss").is_dir(), "Disposable starter without game projects")
    def test_all_native_projects(self):
        for wrapper in SRC.glob("*/build.ps1"):
            if "Build-Native.ps1" not in wrapper.read_text(encoding="utf-8-sig"):
                continue
            with self.subTest(project=wrapper.parent.name):
                generated = schema.generate(wrapper.parent)
                self.assertTrue(generated.endswith("    {}\n};\n"))

    @unittest.skipUnless((SRC / "WarriorsAbyss").is_dir(), "Disposable starter without game projects")
    def test_game_specific_readers(self):
        cases = {
            "GranblueFantasyVersusRising": '"LobbyFPS", "Public lobby FPS", "Unlimited", Kind::Text, 0, 1, "", true',
            "WarriorsAbyss": '"UIAspect", "HUD width", "Auto", Kind::Aspect',
            "HyperLightDrifter": '"HUD Aspect", "HUD width", "Auto", Kind::Choice',
            "Kena": '"Auto|16:9|21:9|32:9|Full", true',
            "KyotoXanadu": '"Auto|16:9|21:9|21.5:9|24:10|32:10|32:9|48:9", true',
            "FIST": '"FOVMultiplier", "Field of view", "1.00", Kind::Decimal, 0.5f, 2.0f, "", true',
            "Lion": '"WalkAreaPercent", "Extra width (%)", "100", Kind::Integer, 0, 100, "", true',
            "BladesAndBattles": '"Unlimited", Kind::Text',
            "MegaManZeroZX": '"Wide|Original", true',
        }
        for game, expected in cases.items():
            with self.subTest(game=game):
                self.assertIn(expected, schema.generate(SRC / game))
        midnight_suns = schema.generate(SRC / "MarvelsMidnightSuns")
        self.assertIn('"DisableChromaticAberration", "Remove colour fringes (chromatic aberration)", "1", Kind::Boolean', midnight_suns)
        self.assertIn('"DisableVignette", "Remove dark corners (vignette)", "1", Kind::Boolean', midnight_suns)
        self.assertNotIn("Offline", schema.generate(SRC / "DawnOfWar4"))
        self.assertNotIn("First Launch Done", schema.generate(SRC / "Conscript"))


if __name__ == "__main__":
    unittest.main()
