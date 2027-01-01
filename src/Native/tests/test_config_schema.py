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

    def test_first_section(self):
        for ini in SRC.glob("*/*.Ultrawide.ini"):
            with self.subTest(ini=ini.name):
                self.assertTrue(ini.read_text(encoding="utf-8-sig").lstrip().startswith(";"),
                                "Put a comment before the first section so Windows ignores a UTF-8 BOM")

    @unittest.skipUnless(sys.platform == "win32", "Windows profile APIs")
    def test_windows_utf8(self):
        import ctypes
        api = ctypes.windll.kernel32
        for game in ("Kena", "Lion", "LiveALive"):
            text = (SRC / game / (game + ".Ultrawide.ini")).read_text(encoding="utf-8-sig")
            header = text[text.index("["):]
            section = header[1:header.index("]")]
            key = next(line.split("=")[0] for line in header.splitlines() if "=" in line and not line.startswith(";"))
            for index, (source, encoding, expected) in enumerate((
                    (text, "utf-8", "42"), (text, "utf-8-sig", "42"), (header, "utf-8-sig", "missing"))):
                path = self.project / f"{game}{index}.ini"
                path.write_text(source.split(key + "=")[0] + key + "=42\n", encoding=encoding)
                a, w = ctypes.create_string_buffer(64), ctypes.create_unicode_buffer(64)
                api.GetPrivateProfileStringA(section.encode(), key.encode(), b"missing", a, 64, str(path).encode("mbcs"))
                api.GetPrivateProfileStringW(section, key, "missing", w, 64, str(path))
                self.assertEqual((a.value.decode(), w.value), (expected, expected), path)

    def test_new_project_and_rebuild(self):
        header = self.project / "Settings.h"

        def build():
            subprocess.run([sys.executable, "-I", "-B", schema.__file__, self.project, header], check=True)
            return header.read_text(encoding="utf-8")

        self.assertIn('GameTitle = "Example Game"', build())
        self.assertIn("Settings[] = {\n    {}\n};", header.read_text(encoding="utf-8"))
        self.ini.write_text('; Café "One" ultrawide fix\n[01. Display]\n; @label Skip startup movies\n; @help Turn off to watch the movies.\nSkipIntro=1\n; @label Player name\n; @help Appears in the results.\nName=A\\B=3\n',
                            encoding="utf-8-sig")
        first = build()
        self.assertIn('GameTitle = "Café \\"One\\""', first)
        self.assertIn('"01. Display", "SkipIntro", "Skip startup movies", "1", Kind::Boolean', first)
        self.assertIn('"A\\\\B=3", Kind::Text', first)
        self.ini.write_text('[Display]\n; @label Menu width\n; @help Controls menu spacing.\nUIAspect="16:9"\n', encoding="utf-8")
        updated = build()
        self.assertIn('"16:9", Kind::Aspect, 0, 1, "Auto|16:9|21:9|32:9", false', updated)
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
; @label Game window size
; @help Leave blank for the usual size.
WindowSize=
""")
        result = schema.generate(self.project)
        self.assertEqual(result.count("Kind::"), 1)
        self.assertIn('"WindowSize", "Game window size", "", Kind::Text', result)

    def test_explicit_metadata_only_applies_to_the_next_key(self):
        result = list(schema.rows("Example", """[General]
; @ui live integer 0 100
; @label Glow strength
; @help Sample explanation for Intensity.
Intensity=0
; @ui choice Normal|High
; @label Shadow detail
; @help Sample explanation for Quality.
Quality=High
; @ui live decimal 0.25 2
; @label Camera distance
; @help Sample explanation for Zoom.
Zoom=1.0
; @ui text
; @label Player name
; @help Sample explanation for Name.
Name=1
; @ui live
; @label Skip studio logos
; @help Sample explanation for SkipIntro.
SkipIntro=0
; @label Restart the level
; @help Sample explanation for Restart.
Restart=0
"""))
        self.assertIn('Kind::Integer, 0, 100, "", true', result[0])
        self.assertIn('Kind::Choice, 0, 1, "Normal|High", false', result[1])
        self.assertIn('Kind::Decimal, 0.25f, 2.0f, "", true', result[2])
        self.assertIn('Kind::Text', result[3])
        self.assertIn('true', result[4])
        self.assertIn('false', result[5])

    def test_requires_player_help(self):
        for tags in ("", "; @label Use desktop resolution", "; @help Pick a screen size.",
                     "; @label Monitor resolution\n; @help Pick a screen size.",
                     "; @label Monitor_Resolution\n; @help Pick a screen size.",
                     "; @label Enabled\n; @help Pick a screen size.",
                     "; @label Use desktop resolution\n; @help Use desktop resolution"):
            with self.subTest(tags=tags), self.assertRaisesRegex(ValueError, "MonitorResolution"):
                list(schema.rows("Example", f"[Display]\n{tags}\nMonitorResolution=1"))
        with self.assertRaisesRegex(ValueError, "Other"):
            list(schema.rows("Example", "[Display]\n; @label Show the map\n; @help Hides the map when off.\nMap=1\nOther=1"))

    def test_dependencies_and_experimental(self):
        text = """[Display]
; @label Show the map
; @help Hides the map when off.
Map=1
; @label Show nearby shops
; @help Adds shop markers. Turn off to hide them.
; @detail Only shops in town have markers.
; @experimental
; @shortcut Ctrl+S
; @requires Map
Shops=1
"""
        rows = list(schema.rows("Example", text))
        self.assertIn('"Only shops in town have markers.", 0, true, "Ctrl+S", "Display"', rows[1])
        with self.assertRaisesRegex(ValueError, "earlier checkbox"):
            list(schema.rows("Example", text.replace("@requires Map", "@requires Missing")))
        moved = list(schema.controls("Example", text + """
; @label HUD width
; @help Choose the width of the HUD.
HUDAspect=16:9
"""))
        self.assertEqual([(c.key, c.parent) for c in moved], [("HUDAspect", -1), ("Map", -1), ("Shops", 1)])

    def test_layout_defaults(self):
        for key in ("HUD Aspect", "UIAspect"):
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "16:9"):
                list(schema.rows("Example", f"[Display]\n{key}=Auto"))

    @unittest.skipUnless((SRC / "LiveALive").is_dir(), "Disposable starter without game projects")
    def test_live_a_live_widths_and_effects(self):
        ini = (SRC / "LiveALive/LiveALive.Ultrawide.ini").read_text(encoding="utf-8-sig")
        controls = {c.key: c for c in schema.controls("LiveALive", ini)}
        self.assertTrue({"SkipIntro", "SkipLogos", "SkipIntroLogos", "RemoveCutsceneBars"}.isdisjoint(controls))
        for key in ("HUDAspect", "UIAspect"):
            control = controls[key]
            self.assertEqual((control.kind, control.options, control.live), ("Width", schema.RATIOS, True))
        for key in ("EnableConsole", "DisableChromaticAberration", "DisableVignette"):
            control = controls[key]
            self.assertEqual((control.kind, control.value), ("Boolean", "1"))
            expected = ("General", False) if key == "EnableConsole" else ("Visual effects", True)
            self.assertEqual((control.heading, control.live), expected)
        display = "[01. Display]\nUIAspect=16:9\nHUDAspect=16:9\n"
        self.assertEqual([c.kind for c in schema.controls("MarvelsMidnightSuns", display)], ["Choice", "Choice"])

    @unittest.skipUnless((SRC / "WarriorsAbyss").is_dir(), "Disposable starter without game projects")
    def test_shared_language(self):
        labels = {
            "skipintro": "Skip startup screens", "skipintrologos": "Skip startup screens",
            "skiplogos": "Skip startup screens", "hudaspect": "HUD width",
            "frameratelimit": "Maximum frames per second", "enableconsole": "Allow console commands",
            "vsync": "Sync frames to the display", "battlevsync": "Sync frames to the display",
            "widewalkarea": "Let fighters move farther apart", "walkareapercent": "Extra movement space (%)",
            "disablevignette": "Remove dark corners", "disablechromaticaberration": "Remove coloured outlines",
            "fovmultiplier": "Gameplay field of view",
        }
        # Some projects use UIAspect for different parts of the game.
        special = {
            "WarriorsAbyss": "HUD width", "HyperLightDrifter": "Button prompt spacing",
            "LiveALive": "Button prompt spacing", "BladesAndBattles": "Menu and HUD width",
            "DawnOfWar4": "Menu and HUD width",
        }
        shared = {}
        for wrapper in SRC.glob("*/build.ps1"):
            if "Build-Native.ps1" not in wrapper.read_text(encoding="utf-8-sig"):
                continue
            game = wrapper.parent.name
            ini = wrapper.parent / f"{game}.Ultrawide.ini"
            if not ini.exists():
                continue
            keys = []
            for control in schema.controls(game, ini.read_text(encoding="utf-8-sig")):
                key = schema.normalized(control.key)
                keys.append(key)
                label, hint = control.label, control.hint
                expected = special.get(game, "Menu width") if key == "uiaspect" else labels.get(key)
                if expected:
                    self.assertEqual(label, expected, (game, key))
                    # Fighting games keep VSync with their experimental smoothing control.
                    if control.parent < 0:
                        self.assertEqual(control.heading, shared.setdefault((label, "heading"), control.heading), (game, key))
                    if key in schema.WIDTHS | {"vsync", "battlevsync", "enableconsole", "fovmultiplier"}:
                        self.assertEqual(hint, shared.setdefault(label, hint), (game, key))
            if "uiaspect" in keys and "hudaspect" in keys:
                self.assertLess(keys.index("hudaspect"), keys.index("uiaspect"), game)

    def test_invalid_definitions_fail_the_build(self):
        for data in ("Key=1\nKEY=0", "Key=" + "é" * 64, "; @ui choice High|Low\nKey=Unknown",
                     "; @ui integer 1 10\nKey=0", "; @ui decimal 1 2\nKey=nan",
                     "; @ui boolan\nKey=1", "MissingEquals", "UIAspect=0:9", "Aspect=21.5:9"):
            with self.subTest(data=data), self.assertRaises(ValueError):
                list(schema.rows("Example", "[Display]\n; @label Sample control\n; @help Explain the effect.\n" + data))

    @unittest.skipUnless((SRC / "WarriorsAbyss").is_dir(), "Disposable starter without game projects")
    def test_all_native_projects(self):
        for wrapper in SRC.glob("*/build.ps1"):
            if "Build-Native.ps1" not in wrapper.read_text(encoding="utf-8-sig"):
                continue
            with self.subTest(project=wrapper.parent.name):
                generated = schema.generate(wrapper.parent)
                self.assertIn("Kind::", generated)
                self.assertTrue(generated.endswith("    {}\n};\n"))

    @unittest.skipUnless((SRC / "WarriorsAbyss").is_dir(), "Disposable starter without game projects")
    def test_game_specific_readers(self):
        cases = {
            "GranblueFantasyVersusRising": '"LobbyFPS", "Public lobby frame limit", "Unlimited", Kind::Text, 0, 1, "", true',
            "WarriorsAbyss": '"UIAspect", "HUD width", "16:9", Kind::Aspect',
            "HyperLightDrifter": '"HUD Aspect", "HUD width", "16:9", Kind::Choice',
            "Kena": '"Auto|16:9|21:9|32:9|Full", true',
            "KyotoXanadu": '"Auto|16:9|21:9|21.5:9|24:10|32:10|32:9|48:9", true',
            "FIST": '"FOVMultiplier", "Gameplay field of view", "1.00", Kind::Decimal, 0.5f, 2.0f, "", true',
            "Lion": '"WalkAreaPercent", "Extra movement space (%)", "100", Kind::Integer, 0, 100, "", true',
            "BladesAndBattles": '"Unlimited", Kind::Text',
            "MegaManZeroZX": '"Original|Wide|Full", true',
        }
        for game, expected in cases.items():
            with self.subTest(game=game):
                self.assertIn(expected, schema.generate(SRC / game))
        mvci = schema.generate(SRC / "MVCI").splitlines()
        self.assertIn('"MonitorResolution", "Use desktop resolution", "1"', mvci[2])
        for key in ("SkipIntro", "SkipLogos", "SkipIntroLogos", "RemoveCutsceneBars"):
            self.assertNotIn(f'"{key}"', "\n".join(mvci))
        strive = schema.generate(SRC / "GuiltyGearStrive")
        for key in ("SkipIntro", "DisableChromaticAberration", "DisableVignette"):
            self.assertNotIn(f'"{key}"', strive)
        for key, index in [("WalkAreaPercent", 4), ("BattleFPS", 6), ("BattleVSync", 6)]:
            self.assertTrue(next(row for row in mvci if f'"{key}"' in row).endswith(f', {index}, true, "", "Experimental"}},'))
        lion = schema.generate(SRC / "Lion").splitlines()
        for key, index in [("WalkAreaPercent", 2), ("BattleFPS", 4), ("BattleVSync", 4)]:
            self.assertTrue(next(row for row in lion if f'"{key}"' in row).endswith(f', {index}, true, "", "Experimental"}},'), key)
        for key in ("EnableConsole", "DisableVignette"):
            self.assertIn('"1", Kind::Boolean, 0, 1, "", true', next(row for row in lion if f'"{key}"' in row))
        self.assertNotIn('"SkipIntro"', schema.generate(SRC / "MegaManZeroZX"))
        midnight_suns = schema.generate(SRC / "MarvelsMidnightSuns")
        self.assertNotIn("offline", midnight_suns.lower())
        for key in ("SkipIntro", "RemoveCutsceneBars"):
            self.assertNotIn(f'"{key}"', midnight_suns)
        self.assertIn('"Right Ctrl+U"', midnight_suns)
        self.assertIn('"DisableChromaticAberration", "Remove coloured outlines", "1", Kind::Boolean', midnight_suns)
        self.assertIn('"DisableVignette", "Remove dark corners", "1", Kind::Boolean', midnight_suns)
        self.assertNotIn("Offline", schema.generate(SRC / "DawnOfWar4"))
        self.assertNotIn("First Launch Done", schema.generate(SRC / "Conscript"))


if __name__ == "__main__":
    unittest.main()
