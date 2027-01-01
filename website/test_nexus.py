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
    def test_more_jewelry_keep_alive_dependency(self):
        row = mod(224, game={"domainName":"sunhaven","name":"Sun Haven"})
        self.assertEqual(nexus.listing(row)["requirements"], [["Keep Alive","",31]])
        row["modRequirements"] = {"nexusRequirements":{"nodes":[dict(
            externalRequirement=False, gameId="5", modId="31", modName="Keep Alive", notes="Use pack")]}}
        self.assertEqual(nexus.listing(row)["requirements"], [["Keep Alive","Use pack",31]])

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

    def test_external_requirements_only_link_to_https(self):
        def req(name, url):
            return dict(modName=name, url=url, notes="", externalRequirement=True)
        listing = nexus.listing(mod(9, modRequirements={"nexusRequirements": {"nodes": [
            req("A &amp; B", "https://example.org/tools/"),
            req("Bad", "javascript:bad"), req("No link", None),
        ]}}))
        self.assertEqual(listing["requirementUrls"], {"A & B": "https://example.org/tools/"})
        self.assertEqual(len(listing["requirements"]), 3)

    def test_shortcuts_count_by_domain_escape_names_and_use_local_navigation(self):
        mods = [nexus.listing(mod(i)) for i in range(2)]
        menu = nexus.render_mod_menu("<!-- mod shortcuts -->", mods)
        self.assertEqual(menu, '<a href="/mods/?game=game" target="_self">A &amp; B <span>2</span></a>')
        self.assertFalse(nexus.image("https://images.nexusmods.com.example.org/file.jpg"))
        self.assertTrue(mods[0]["picture"])

    def test_collection_links_keep_full_index_but_skip_duplicates_in_shortcuts(self):
        games = [
            dict(name="A & B", tag="Shared", page="Game", nexusMod="game/1", packages=[5]),
            dict(name="Other", tag="Other", nexusMod="other/2", packages=[6]),
        ]
        other = dict(domainName="other", name="Other")
        rows = [nexus.listing(m) for m in (mod(1), mod(2), mod(2, game=other))]
        with tempfile.TemporaryDirectory() as tmp, patch("nexus.catalog", return_value=rows):
            mods = nexus.build_mods(Path(tmp), games)
            self.assertEqual(json.loads((Path(tmp) / "mods.json").read_bytes()), mods)
        self.assertEqual([m.get("ultrawidePage") for m in mods], ["Game", None, "Other"])
        menu = nexus.render_mod_menu("<!-- mod shortcuts -->", mods)
        self.assertIn("A &amp; B <span>1</span>", menu)
        self.assertNotIn("Other", menu)

    def test_extension_uses_target_game_hub_without_changing_tool_category(self):
        listing = nexus.listing(mod(571, game=dict(domainName="site", name="Modding Tools")))
        games = [dict(name="Graveyard Keeper", tag="GraveyardKeeper", steam=599140,
                      external="https://www.nexusmods.com/graveyardkeeper/mods/81")]
        with tempfile.TemporaryDirectory() as tmp, patch("nexus.catalog", return_value=[listing]):
            entry, = nexus.build_mods(Path(tmp), games)
        self.assertEqual(entry["hub"], "599140")
        self.assertEqual(entry["domain"], "site")
        self.assertIsNone(entry["steam"])

    def test_cached_listings_follow_current_package_availability(self):
        game = dict(name="Game", tag="Current", nexusMod="game/1", packages=[5])
        for changes, expected in [({}, "Current"), (dict(retired="Replaced"), None),
                                  (dict(packages=[]), None), (dict(external="https://example.org"), None)]:
            cached = [dict(nexus.listing(mod()), ultrawidePage="Old")]
            with self.subTest(changes=changes), tempfile.TemporaryDirectory() as tmp, \
                    patch("nexus.catalog", side_effect=OSError("offline")), patch("builtins.print"), \
                    patch("nexus.urlopen", return_value=BytesIO(json.dumps(cached).encode())):
                entry, = nexus.build_mods(Path(tmp), [dict(game, **changes)])
                self.assertEqual(entry.get("ultrawidePage"), expected)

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
            previous.return_value = BytesIO(b'[{"domain":"game","game":"Missing ID"}]')
            self.assertEqual(nexus.build_mods(root, games), [])
            previous.side_effect = OSError("no site yet")
            self.assertEqual(nexus.build_mods(root, games), [])
            page = (Path(__file__).parent / "public/index.html").read_text(encoding="utf-8")
            self.assertIn("https://www.nexusmods.com/profile/p1xel8ted/mods", nexus.render_mod_menu(page, []))
