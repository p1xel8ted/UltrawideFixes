import unittest
import tempfile
from pathlib import Path
from xml.etree import ElementTree as ET

import news


class NewsTests(unittest.TestCase):
    def test_feeds_share_stable_ids_and_escape_release_text(self):
        project = dict(game="A & B", steam=3, kind="fix", status="listed")
        page = dict(project="fix:A", name="A & B", updated="2027-01-01T00:00:00Z", url="https://example.org/#game/A")
        registry = dict(projects={"fix:A": project}, pages={"A": page, "mod:g/1": dict(page, nexus="url")})
        rows = list(news.entries(registry, [], [], {"A": ["<test> & more"]}))
        self.assertEqual(len(set(r["uid"] for r in rows)), 2)
        self.assertIn("A &amp; B", news.article(rows[0]))
        self.assertNotIn("<test>", news.article(rows[0]))
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            news.feeds(root, rows)
            rss = ET.parse(root / "rss.xml")
            atom = ET.parse(root / "atom.xml")
            self.assertEqual([i.text for i in rss.findall("channel/item/guid")],
                             [i.text for i in atom.findall("a:entry/a:id", {"a":news.ATOM})])
            self.assertEqual(rss.findtext("channel/item/title"), rows[0]["title"])
        project["status"] = "retired"
        self.assertFalse(list(news.entries(registry, [], [], {})))
