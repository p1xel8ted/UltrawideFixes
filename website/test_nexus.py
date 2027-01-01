from io import BytesIO
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import nexus


def mod(number=1, **values):
    return {
        "uploader": {"memberId": nexus.MEMBER}, "game": {"domainName": "game", "name": "A & B"},
        "gameId": 5, "status": "published", "adultContent": False, "modId": number, "uid": str(number),
        "name": "Widget", "version": "1.2", "summary": "More &amp; less",
        "updatedAt": "2026-01-01T00:00:00Z", "downloads": 12, "endorsements": 4,
        "pictureUrl": "https://staticdelivery.nexusmods.com/image.jpg", "thumbnailLargeUrl": None,
        **values,
    }


class NexusTests(unittest.TestCase):
    @patch("nexus.fetch_page")
    def test_pagination_uses_actual_page_size_including_filtered_entries(self, fetch):
        fetch.side_effect = [
            {"totalCount": 4, "nodes": [mod(), mod(2, status="hidden")]},
            {"totalCount": 4, "nodes": [mod(3, adultContent=True), mod(4)]},
        ]
        rows = nexus.catalog()
        self.assertEqual([r["id"] for r in rows], [1, 4])
        self.assertEqual([call.args[0] for call in fetch.call_args_list], [0, 2])
        self.assertEqual(rows[0]["summary"], "More & less")
        self.assertNotIn("uploader", rows[0])

    def test_invalid_pages_fail_before_publication(self):
        for nodes in [[], [mod(), mod()], [mod(uploader={"memberId": 9})],
                      [mod(game={"domainName": "../bad", "name": "Game"})]]:
            with self.subTest(nodes=nodes), patch("nexus.fetch_page", return_value={"totalCount": 2, "nodes": nodes}):
                with self.assertRaises(ValueError):
                    nexus.catalog()

    def test_dependencies_only_link_by_matching_game_and_id(self):
        req = {"modName": "Pack", "gameId": "5", "modId": "1", "notes": "Optional", "externalRequirement": False}
        row = nexus.listing(mod(9, modRequirements={
            "nexusRequirements": {"nodes": [req, dict(req, gameId="6"), dict(req, externalRequirement=True)]},
            "dlcRequirements": [{"gameExpansion": {"name": "DLC"}, "notes": None}],
        }))
        self.assertEqual([r[2] for r in row["requirements"]], [1, None, None, None])
        self.assertEqual(row["requirements"][0][:2], ["Pack", "Optional"])

    def test_shortcuts_count_by_domain_escape_names_and_use_local_navigation(self):
        mods = [nexus.listing(mod(i)) for i in range(2)]
        menu = nexus.render_mod_menu("<!-- mod shortcuts -->", mods)
        self.assertEqual(menu, '<a href="/mods/?game=game" target="_self">A &amp; B <span>2</span></a>')
        self.assertFalse(nexus.image("https://images.nexusmods.com.example.org/file.jpg"))
        self.assertTrue(mods[0]["picture"])

    @patch("nexus.urlopen")
    @patch("nexus.catalog", side_effect=OSError("unavailable"))
    @patch("builtins.print")
    def test_failure_keeps_previous_catalog_or_leaves_profile_link(self, log, fetch, previous):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            rows = [nexus.listing(mod())]
            previous.return_value = BytesIO(json.dumps(rows).encode())
            games = [{"name": "A & B", "steam": 123}]
            rows[0]["steam"] = 123
            self.assertEqual(nexus.build_mods(root, games), rows)
            self.assertEqual(json.loads((root / "mods.json").read_bytes()), rows)
            previous.side_effect = OSError("no site yet")
            self.assertEqual(nexus.build_mods(root, games), [])
            page = (Path(__file__).parent / "public/index.html").read_text(encoding="utf-8")
            self.assertIn("https://www.nexusmods.com/profile/p1xel8ted/mods", nexus.render_mod_menu(page, []))
