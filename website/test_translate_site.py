import json
import unittest
import tempfile
from pathlib import Path
from unittest.mock import patch

import translate_site as site
import translation_audit as audit


class TranslationTests(unittest.TestCase):
    @patch("translate_site.collect", return_value={"New string", "Search"})
    @patch("translate_site.translate")
    def test_failed_model_keeps_other_languages(self, translate, collect):
        def model(code, sources, seed, cache):
            self.assertNotIn("Search", sources)
            if code == "de":
                raise OSError("unavailable")
            seed["New string"] = "Nouveau texte"
        translate.side_effect = model
        with tempfile.TemporaryDirectory() as root:
            site.build_packs(Path(root), Path(root), languages=["de", "fr"])
            for code in ["de", "fr"]:
                pack = json.loads((Path(root) / "locales" / (code + ".json")).read_text("utf8"))
                self.assertEqual("New string" in pack["content"], code == "fr")

    def test_damaged_labels(self):
        for result in ("....", "� Broken", "6,000원", "<unk> text"):
            self.assertTrue(audit.problems("Credits", result))
        self.assertTrue(audit.problems("Open {game}", "Ouvrir {mod}"))
        self.assertFalse(audit.problems("Limit of 3,000", "Limite de 3 000"))

    def test_translation_report(self):
        pack = {"ui": {"Open": "Ouvrir"}, "content": {"Old": "Vieux", "Open file.dll": "Fichier.exe"}}
        report = audit.inspect(pack, {"Open", "Close"}, {"Open file.dll", "New"}, {"Old": "Vieux"})
        self.assertEqual(report["alerts"]["missing label"], ["Close"])
        self.assertEqual(report["alerts"]["changed technical details"], ["Open file.dll"])
        self.assertEqual(report["alerts"]["stale published text"], ["Old"])
        self.assertEqual(report["staleSeed"], ["Old"])
        self.assertEqual(report["pending"], ["New"])

    def test_interface_keys(self):
        keys = None
        for code in site.MODELS:
            file = site.HERE / "interface" / (code + ".json")
            labels = json.loads(file.read_text(encoding="utf8"))
            self.assertTrue(all(value.strip() for value in labels.values()), code)
            keys = keys or set(labels)
            self.assertEqual(keys, set(labels), code)

    def test_skip_code(self):
        parser = site.Strings()
        parser.feed("<p>Press <kbd>Home</kbd></p><pre><code>foo()</code></pre>")
        self.assertEqual(parser.result, {"Press"})

    @patch("translate_site.engine")
    def test_only_new_text(self, engine):
        seed = {"Open": "Ouvrir"}
        engine.return_value.return_value = ["Fermer"]
        site.translate("fr", {"Open", "Close"}, seed, None)
        engine.return_value.assert_called_once_with(["Close"])
        self.assertEqual(seed["Close"], "Fermer")

    def test_details(self):
        self.assertFalse(site.preserves_details("Install fix.dll", "Installer fix.exe"))
        self.assertFalse(site.preserves_details("Install version 2", "Installer version 20"))
        self.assertFalse(site.preserves_details("Go here", "Voir https://example.org"))
        self.assertTrue(site.preserves_details("Install fix.dll", "Installer fix.dll"))
