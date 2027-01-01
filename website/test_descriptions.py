import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from descriptions import render_description, write_descriptions
from nexus import build_mods


class DescriptionTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.source = self.root / "source"
        self.output = self.root / "site"
        self.output.mkdir()
        self.mod = {"domain": "keeper", "game": "Keeper", "id": 41, "uid": "123", "summary": "From Nexus"}

    def add_page(self, folder="Keeper/SaveNow", **overrides):
        page = self.source / folder
        page.mkdir(parents=True)
        record = dict(domain="keeper", modId=41, uid="123", summary="From GitHub", internal="private note")
        record.update(overrides)
        (page / "mod.json").write_text(json.dumps(record), encoding="utf-8")
        (page / "README.md").write_text("# Save Now\n\n## Setup\n\nInstall **here**.", encoding="utf-8")
        return page

    def test_summary_and_detail_only_for_matching_public_listing(self):
        self.add_page()
        draft = self.add_page("Other/Draft", domain="other", uid="777")
        (draft / "README.md").write_text("private draft", encoding="utf-8")
        with patch("nexus.catalog", return_value=[self.mod]):
            build_mods(self.output, [], self.source)
        published, = json.loads((self.output / "mods.json").read_bytes())
        self.assertEqual(published["summary"], "From GitHub")
        self.assertTrue(published["hasDescription"])
        text = json.loads((self.output / "descriptions/keeper/41.json").read_bytes())["html"]
        self.assertNotIn("<h1", text)
        self.assertIn("<strong>here</strong>", text)
        files = [p for p in self.output.rglob("*") if p.is_file()]
        self.assertEqual(len(files), 2)
        for p in files:
            self.assertNotIn(b"private", p.read_bytes())

    def test_reject_wrong_uid_and_duplicate_sources(self):
        self.add_page()
        with self.assertRaises(ValueError):
            write_descriptions(self.output, [dict(self.mod, uid="999")], self.source)
        self.add_page("Keeper/Copy")
        with self.assertRaises(ValueError):
            write_descriptions(self.output, [self.mod], self.source)

    def test_collection_overlap_still_publishes_the_original_mod_detail(self):
        self.add_page()
        game = dict(name="Keeper", tag="Keeper", packages=[1], nexusMod="keeper/41")
        with patch("nexus.catalog", return_value=[self.mod]):
            entry, = build_mods(self.output, [game], self.source)
        self.assertEqual(entry["ultrawidePage"], "Keeper")
        self.assertTrue(entry["hasDescription"])
        self.assertTrue((self.output / "descriptions/keeper/41.json").is_file())

    def test_symlink_cannot_export_another_file(self):
        page = self.add_page()
        link = page / "README.md"
        link.unlink()
        try:
            link.symlink_to(page / "mod.json")
        except OSError:
            self.skipTest("Symlinks unavailable")
        with self.assertRaises(ValueError):
            write_descriptions(self.output, [self.mod], self.source)

    def test_stale_public_list_does_not_publish_new_private_content(self):
        self.add_page()
        stale = dict(self.mod, hasDescription=True)
        with patch("nexus.catalog", side_effect=OSError("offline")), patch("nexus.urlopen") as previous, \
                patch("builtins.print"):
            previous.return_value.__enter__.return_value.read.return_value = json.dumps([stale])
            result, = build_mods(self.output, [], self.source)
        self.assertEqual(result["summary"], "From Nexus")
        self.assertNotIn("hasDescription", result)
        self.assertFalse((self.output / "descriptions").exists())

    def test_markdown_links_images_and_raw_html(self):
        rendered = render_description(
            "## Setup\n\n[Website](https://example.org) [relative](../../private)\n\n"
            "![Screenshot](https://example.org/img.png)\n\n[bad](javascript:alert(1))\n\n"
            "<script>bad()</script>\n\n- One\n- Two\n\n## Setup"
        )
        self.assertIn('id="release-setup-1"', rendered)
        self.assertIn('href="https://example.org"', rendered)
        self.assertIn('src="https://example.org/img.png"', rendered)
        self.assertIn("<li>One</li>", rendered)
        self.assertNotIn("release-banner", rendered)
        self.assertNotIn("github.com", rendered)
        self.assertNotIn("<script", rendered)
        self.assertNotIn('href="javascript:', rendered)
