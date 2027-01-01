import json
import unittest
from unittest.mock import patch

import translate_site as site


class TranslationTests(unittest.TestCase):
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
