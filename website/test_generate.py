from importlib.util import find_spec
from io import BytesIO
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import generate
from readme import END, START


class DetailPageTests(unittest.TestCase):
    def test_collections_require_all_picks_to_be_public_active_mods(self):
        pages = {f"mod:sunhaven/{i}": {"project": str(i), "listed": True} for i in (7, 199)}
        projects = {str(i): dict(kind="mod", status="listed", steam=1432860) for i in (7, 199)}
        registry = dict(pages=pages, projects=projects)
        self.assertEqual(generate.starter_collections(registry)["sunhaven"]["ids"], [7, 199])
        for key, value in (("status", "deprecated"), ("kind", "fix")):
            with patch.dict(projects["7"], {key: value}):
                self.assertEqual(generate.starter_collections(registry), {})
        pages["mod:sunhaven/199"]["listed"] = False
        self.assertEqual(generate.starter_collections(registry), {})
        del pages["mod:sunhaven/199"]
        self.assertEqual(generate.starter_collections(registry), {})

    def test_latest_changes(self):
        notes = '<h2 id="release-changes">Changes</h2><p>1.1</p><ul><li>Fix <b>A &amp; B</b></li></ul>'
        self.assertEqual(generate.latest_changes(notes + "<ul><li>Old</li></ul>"), ["Fix A & B"])
        self.assertEqual(generate.latest_changes("<ul><li>Features</li></ul>"), [])

    def test_issue_routes_use_the_canonical_repo_and_distribution_versions(self):
        data = {"projects": {"fix:A": {"repository": "owner/fixes"}, "ext": {"repository": None}},
                "pages": {"A": {"project": "fix:A", "packages": [{"version": "1.1"}, {"version": "1.2"}]},
                          "mod:a/1": {"project": "fix:A", "nexus": "link", "version": "1.0"},
                          "mod:site/99999": {"project": "ext", "nexus": "link"}}}
        self.assertEqual(generate.issue_targets(data, False), {"A": ["owner/fixes", "1.1 / 1.2"]})
        self.assertEqual(generate.issue_targets(data, True), {
            "mod:a/1": ["owner/fixes", "1.0"], "mod:site/99999": ["p1xel8ted/Game-Mods", ""]})

    @patch.dict("os.environ", {"REQUESTS_API": "https://test.example.workers.dev", "TURNSTILE_SITE_KEY": "test-site-key",
                               "UW_LOGIN_CLIENT_ID": "Iv1PublicClient"}, clear=True)
    def test_shared_layout_and_scripts(self):
        with tempfile.TemporaryDirectory() as folder:
            output = Path(folder)
            shared = (generate.HERE / "detail.js").read_text(encoding="utf-8")
            for name in ("index.html", "mods.html", "library.js", "mods.js", "checklist.js"):
                shutil.copyfile(generate.HERE / "public" / name, output / name)
            generate.build_details(output)
            hubs = (output / "preferences.js").read_text(encoding="utf-8")
            self.assertIn('const api = "https://test.example.workers.dev"', hubs)
            for html, script in (("index.html", "library.js"), ("mods.html", "mods.js")):
                page = (output / html).read_text(encoding="utf-8")
                ids = re.findall(r'\bid="([^"]+)"', page)
                self.assertEqual(len(ids), len(set(ids)), html)
                self.assertTrue({"detail", "releaseTools", "share", "viewer", "sections", "notes"} <= set(ids))
                self.assertNotIn("<!-- detail page -->", page)
                self.assertTrue({"saveFix", "followGame", "accountButton", "accountDialog", "accountError",
                                 "saved", "total", "followingList"} <= set(ids))
                self.assertIn('id="accountButton" data-api="https://test.example.workers.dev" data-client="Iv1PublicClient"', page)
                self.assertTrue({"reactionPanel", "siteTotals"} <= set(ids))
                self.assertTrue({"feedButton", "feed", "myUpdates", "feedFilter", "feedList", "feedRead"} <= set(ids))
                self.assertTrue({"compat", "compatChoices", "compatEditor", "compatIssue"} <= set(ids))
                self.assertTrue({"guideOpen", "guide", "guideCopy", "guideSteps", "guideHelp"} <= set(ids))
                sidebar = ["packages", "release", "installation", "guideOpen", "releaseActions", "contents"]
                if html == "mods.html":
                    sidebar.insert(sidebar.index("guideOpen"), "dependencies")
                    sidebar.insert(sidebar.index("releaseActions"), "versionChecks")
                self.assertEqual([key for key in ids if key in sidebar], sidebar)
                self.assertEqual("versionChecks" in ids, html == "mods.html")
                self.assertLess(page.index('id="releaseTools"'), page.index('id="compat"'))
                for name in ("requestPanel", "githubNotice"):
                    self.assertEqual(name in ids, html == "index.html")
                for name in ("summary", "dependencies", "requiredBy", "files", "nexusEndorsements",
                             "collectionEditor", "publicCollections", "buildCollection", "myLibrary", "shelfItems"):
                    self.assertEqual(name in ids, html == "mods.html")
                if html == "mods.html":
                    self.assertIn('<span id="nexusEndorsements" role="img">', page)
                    self.assertLess(page.index('id="siteTotals"'), page.index('id="nexusEndorsements"'))
                    self.assertNotIn("cover", ids)
                    self.assertNotIn("picture", ids)
                    card = page.split('<template id="card">', 1)[1].split("</template>", 1)[0]
                    self.assertIn("<img ", card)
                    self.assertIn('title="Nexus Mods endorsements"><span class="endorsements">', card)
                    self.assertLess(card.index('class="downloads"'), card.index('class="endorsements"'))
                source = (output / script).read_text(encoding="utf-8")
                self.assertTrue(source.startswith(shared))
                self.assertEqual(source.count("function showReactions("), 1)

    @patch.dict("os.environ", {"REQUESTS_API": "https://test.example.workers.dev",
                               "UW_LOGIN_CLIENT_ID": "Iv1PublicClient"}, clear=True)
    def test_owner_dashboard_never_asks_for_a_moderator_key_on_pages(self):
        with tempfile.TemporaryDirectory() as folder:
            generate.build_management(Path(folder))
            root = Path(folder) / "manage"
            page = (root / "index.html").read_text(encoding="utf-8")
            self.assertIn('data-api="https://test.example.workers.dev"', page)
            self.assertNotIn('id="token"', page)
            self.assertNotIn("Admin token", page)
            self.assertIn("Content-Security-Policy", page)
            self.assertEqual({p.name for p in root.iterdir()},
                             {"index.html", "moderation.js", "maintenance.js", "inbox.js", "priority.js", "roadmap.js", "moderation.css"})
            self.assertIn('class="brand" href="https://www.p1xel8ted.dev/"', page)

    def test_cross_collection_updates_use_distinct_public_ids(self):
        game = dict(name="Test", page="Test", tag="Test", engine="Unity", loader="ASI", packages=[],
                    updated="2026-01-02T01:02:03Z", downloads=12)
        mod = dict(game="Test", domain="test", id=1, name="Save", updated="2026-01-03T01:02:03Z", summary="Example")
        other = dict(mod, domain="other", game="Other")
        registry = generate.build_registry([game], [game], {"Test": {"assets": []}}, [mod, other])
        self.assertEqual(generate.follow_pages(registry), [
            dict(page="Test", name="Test", updated=game["updated"]),
            dict(page="mod:test/1", game="Test", name="Save", updated=mod["updated"]),
            dict(page="mod:other/1", game="Other", name="Save", updated=other["updated"]),
        ])


def game(**changes):
    return dict({"name": "Game", "tag": "Game", "engine": "Unity", "loader": "BepInEx 5",
                 "steam": 42, "packages": [11, 12]}, **changes)


def release(**changes):
    def asset(name, number, day, downloads):
        return {"name": name, "id": number, "created_at": f"2026-01-{day:02}T00:00:00Z",
                "download_count": downloads, "state": "uploaded"}

    return dict({
        "id": 123, "name": "Game", "tag_name": "Game", "draft": False, "prerelease": False,
        "body": "## Features\r\n- Wider menus.\r\n", "body_html": "<h2>Features</h2><ul><li>Wider menus.</li></ul>",
        "published_at": "2025-01-01T00:00:00Z",
        "assets": [asset("01.Linux.zip", 12, 3, 5), asset("01.Windows.zip", 11, 2, 9),
                   asset("999.old.zip", 10, 4, 23)],
    }, **changes)


class CatalogTests(unittest.TestCase):
    def test_downloads_include_archives_but_update_date_uses_only_current_packages(self):
        rows = [release(), release(draft=True), release(prerelease=True)]
        entry, = generate.build_catalog([game(hero=True)], rows)
        self.assertEqual(entry["downloads"], 37)
        self.assertEqual(entry["updated"], "2026-01-03T00:00:00Z")
        self.assertEqual(entry["page"], "Game")
        self.assertNotIn("reactions", entry)
        self.assertEqual(entry["hero"], generate.STEAM + "42/library_hero.jpg")

    def test_shared_release_preserves_both_titles_and_covers(self):
        games = [game(), game(name="Another", page="Another", steam=43)]
        entries = generate.build_catalog(games, [release()])
        self.assertEqual([g["name"] for g in entries], ["Game", "Another"])
        self.assertEqual([g["page"] for g in entries], ["Game", "Another"])
        self.assertNotEqual(entries[0]["cover"], entries[1]["cover"])
        self.assertEqual([g["downloads"] for g in entries], [37, 37])

    def test_cleanup_preserves_downloads_at_every_stage(self):
        history = {"Game": {"prior": 100, "assets": {"10": 23}}}
        games = [game(), game(name="Another", page="Another")]
        row = release()
        before = generate.build_catalog(games, [row], history)
        self.assertEqual([g["downloads"] for g in before], [137, 137])
        row["assets"].pop()
        self.assertEqual(generate.build_catalog(games, [row], history), before)

        # A new Windows package replaces the old one. Linux stays current.
        windows = row["assets"][1]
        windows["name"] = "999.Windows.zip"
        date = "2026-02-01T00:00:00Z"
        row["assets"].append(dict(windows, name="01.Windows.zip", id=21, download_count=7, created_at=date))
        for g in games:
            g["packages"] = [12, 21]
        entries = generate.build_catalog(games, [row], history)
        self.assertEqual([g["downloads"] for g in entries], [144, 144])
        self.assertTrue(all(not g["approximate"] for g in entries))
        self.assertTrue(all(g["updated"] == date for g in entries))

    def test_duplicate_history_keys_cannot_silently_replace_counts(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "history.json"
            for text in ('{"Game": {}, "Game": {}}', '{"Game": {"assets": {"10": 2, "10": 4}}}'):
                path.write_text(text, encoding="utf-8")
                with self.assertRaisesRegex(ValueError, "Duplicate"):
                    generate.read_history(path)

    def test_retired_downloads_survive_removal_of_last_asset(self):
        history = {"Game": {"assets": {"10": 795}}}
        entry, = generate.build_catalog([game(packages=[], retired="See replacement")],
                                        [release(assets=[])], history)
        self.assertEqual(entry["downloads"], 795)

    def test_reject_invalid_history(self):
        for history in ({"Unknown": {"prior": 1}}, {"Game": {"prior": True}},
                        {"Game": {"assets": {"10": -3}}}, {"Game": {"approximate": "no"}},
                        {"Game": {"assets": {"01": 4}}}, {"Game": {"pror": 7}}):
            with self.subTest(history=history), self.assertRaises(ValueError):
                generate.build_catalog([game()], [release()], history)
        with self.assertRaisesRegex(ValueError, "repeated"):
            generate.validate_history({"A": {"assets": {"1": 7}}, "B": {"assets": {"1": 8}}}, {"A", "B"})

    def test_retired_and_external_releases_can_have_no_packages(self):
        row = release(assets=[], body=None)
        entry, = generate.build_catalog([game(packages=[], retired="See replacement")], [row])
        self.assertTrue(entry["retired"])
        self.assertEqual(entry["updated"], row["published_at"])
        self.assertEqual(entry["downloads"], 0)

    def test_disabled_artwork_uses_only_local_fallback(self):
        row = release(tag_name="2XKO", body="## Screenshots\n![game](https://github.com/scene)")
        entry, = generate.build_catalog([game(tag="2XKO", artwork=False, hero=True)], [row])
        self.assertEqual((entry["cover"], entry["hero"]), ("", ""))

    def test_invalid_identifiers_and_duplicates(self):
        for bad in (game(steam=True), game(steam=0), game(tag="../Game"), game(packages=[0]),
                    game(page="../Game"), game(page=True), game(page="a" * 129), game(external="https://example.org"),
                    game(packages=[True]), game(packages=[11, 11]), game(packages=[12, 11]),
                    game(cover="http://example.org/image"), game(private_note="local")):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                generate.validate([bad])
        with self.assertRaises(ValueError):
            generate.validate([game(), game(name="GAME")])
        with self.assertRaisesRegex(ValueError, "Duplicate game page"):
            generate.validate([game(), game(name="Another", page="game")])
        with self.assertRaises(ValueError):
            generate.public_releases([release(), release()])

    def test_nexus_mod_keys_survive_sync_and_must_be_unique(self):
        games = [game(nexusMod="terra-memoria/1"), game(name="Other", tag="Other", nexusMod="other/1")]
        generate.validate(games)
        self.assertEqual(json.loads(generate.catalog_text(games)), games)
        for key in ("Game", "game/0", "game/01", "../game/1", 123, None):
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "Invalid Nexus mod"):
                generate.validate([game(nexusMod=key)])
        with self.assertRaisesRegex(ValueError, "Duplicate Nexus mod"):
            generate.validate([games[0], dict(games[1], nexusMod="terra-memoria/1")])

    def test_incomplete_or_mismatched_publication_defers_build(self):
        uploading = release()
        uploading["assets"][0]["state"] = "starter"
        replaced = release()
        replaced["assets"][1]["id"] = 999
        for rows in ([], [release(draft=True)], [release(prerelease=True)], [uploading],
                     [release(), release(tag_name="New")], [replaced], [release(assets=[])]):
            with self.subTest(rows=rows), self.assertRaises(generate.PendingRelease):
                generate.build_catalog([game()], rows)

    def test_large_releases_fetch_all_assets(self):
        large = release(assets=[{}] * 30)
        with patch.object(generate, "github_pages", side_effect=[[large], [{"id": 88}]]) as fetch:
            self.assertEqual(generate.releases()[0]["assets"], [{"id": 88}])
            fetch.assert_called_with("releases/123/assets")

    @patch("generate.subprocess.check_output", return_value=b"[[]]")
    def test_requests_rendered_release_html_and_markdown(self, fetch):
        generate.releases()
        command, = fetch.call_args.args
        self.assertIn("Accept: application/vnd.github.full+json", command)


class GamePageTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def detail(self, name="Game"):
        script = (self.root / "releases" / f"{name}.js").read_text(encoding="utf-8")
        return json.loads(script.removeprefix("document.currentScript.release = ").strip().removesuffix(";"))

    def test_shared_release_keeps_complete_notes_and_only_current_packages(self):
        games = [game(), game(name="Another", page="Another", artwork=False)]
        html = ('<img src="https://example.org/banner"><h2>Features</h2><p>Wider menus.</p>'
                '<h2>Installation</h2><p>Open <a href="https://example.org/guide">the guide</a>.</p>')
        generate.write_game_pages(self.root, games, [release(body_html=html), release(draft=True)])
        first = self.detail()
        self.assertIn('id="release-installation"', first["notes"])
        self.assertIn('href="https://example.org/guide"', first["notes"])
        self.assertIn('src="https://example.org/banner"', first["notes"])
        self.assertNotIn("<img", self.detail("Another")["notes"])
        self.assertEqual(first["files"], self.detail("Another")["files"])
        self.assertEqual(generate.read_json(self.root / "reaction-pages.json"), ["Game", "Another"])
        self.assertEqual(generate.read_json(self.root / "reaction-releases.json"), {"Game": 123, "Another": 123})
        self.assertEqual(first["reactions"], {})
        self.assertEqual([f["name"] for f in first["files"]], ["01.Linux.zip", "01.Windows.zip"])
        for file in first["files"]:
            self.assertEqual(file["url"], f"https://github.com/{generate.REPOSITORY}/releases/download/Game/{file['name']}")

    def test_github_counts_only_include_populated_emoji(self):
        counts = {"+1": 7, "eyes": 1, "rocket": 0, "total_count": 8, "url": "https://api.github.com/"}
        games = [game(), game(name="Another", page="Another")]
        rows = [release(reactions=counts)]
        generate.write_game_pages(self.root, games, rows)
        self.assertEqual(self.detail()["reactions"], {"+1": 7, "eyes": 1})
        for entry in generate.build_catalog(games, rows):
            self.assertEqual(entry["reactions"], self.detail(entry["page"])["reactions"])

    def test_retired_and_external_pages(self):
        generate.write_game_pages(self.root, [game(retired="See replacement")], [release()])
        self.assertEqual(self.detail()["files"], [])
        self.assertEqual(self.detail()["retired"], "See replacement")
        url = "https://www.nexusmods.com/example/mods/123"
        generate.write_game_pages(self.root, [game(packages=[], external=url)], [release(assets=[])])
        self.assertEqual(self.detail()["external"], url)
        self.assertEqual(self.detail()["files"], [])

    def test_missing_html_does_not_publish_an_empty_release(self):
        with self.assertRaisesRegex(ValueError, "Missing rendered"):
            generate.write_game_pages(self.root, [game()], [release(body_html=None)])


class GameRequestTests(unittest.TestCase):
    @patch.dict("os.environ", {"REQUESTS_API": "https://test.example.workers.dev", "TURNSTILE_SITE_KEY": "test-site-key",
                               "UW_LOGIN_CLIENT_ID": "Iv1PublicClient", "GITHUB_LOGIN": "private"}, clear=True)
    def test_expose_only_public_github_app_id(self):
        page = generate.configure_requests('<button id="accountButton" hidden>')
        self.assertIn('data-client="Iv1PublicClient"', page)
        self.assertNotIn("private", page)
        with patch.dict("os.environ", {"UW_LOGIN_CLIENT_ID": 'invalid"attr'}), self.assertRaises(ValueError):
            generate.configure_requests(page)

    @patch.dict("os.environ", {}, clear=True)
    def test_static_fallback_and_public_worker_settings(self):
        import os
        page = '<div id="requestPanel" hidden>'
        self.assertEqual(generate.configure_requests(page), page)
        os.environ["REQUESTS_API"] = "https://requests.example.workers.dev/"
        with self.assertRaises(ValueError):
            generate.configure_requests(page)
        os.environ["TURNSTILE_SITE_KEY"] = "public-site-key"
        os.environ["TURNSTILE_SECRET"] = "never-publish-this"
        self.assertEqual(generate.configure_requests(page),
                         '<div id="requestPanel" data-api="https://requests.example.workers.dev" '
                         'data-sitekey="public-site-key" hidden>')
        os.environ["REQUESTS_API"] = 'https://example.workers.dev/"'
        with self.assertRaises(ValueError):
            generate.configure_requests(page)

    @staticmethod
    def issue(number, title, votes, *labels):
        return dict(number=number, title=title, state="open", labels=[{"name": label} for label in labels],
                    reactions={"+1": votes, "heart": 9}, body="User details", user={"login": "someone"})

    @patch("generate.subprocess.check_output")
    def test_all_pages_rank_only_open_requests_by_issue_thumbs_up(self, fetch):
        rows = [
            self.issue(1, "[Broforce] Request", 1, "request"),
            self.issue(2, "Arkham Horror fix request", 3, "request", "Planned"),
            self.issue(3, "Bug", 10, "bug"),
            dict(self.issue(4, "PR", 12, "request"), pull_request={}),
            dict(self.issue(5, "Closed", 44, "request"), state="closed"),
            self.issue(6, "[Game request] 新作 & <Game>", 4, "Request", "planned", "in progress"),
            self.issue(7, "Regular title", 3, "request", "declined"),
        ]
        fetch.return_value = json.dumps([rows[:4], rows[4:]]).encode()
        self.assertEqual(generate.game_requests(), [
            dict(number=6, name="新作 & <Game>", votes=4, status="In progress"),
            dict(number=2, name="Arkham Horror", votes=3, status="Planned"),
            dict(number=7, name="Regular title", votes=3, status="Declined"),
            dict(number=1, name="Broforce", votes=1, status="Requested"),
        ])
        command, = fetch.call_args.args
        self.assertIn("--paginate", command)
        self.assertIn("--slurp", command)
        self.assertIn("/issues?per_page=100&state=open&labels=request", command[-1])

    def test_existing_labels_can_decline_requests(self):
        for label in ("wontfix", "unable to fix"):
            issue = self.issue(1, "Title", 0, "request", "planned", label)
            self.assertEqual(generate.build_requests([issue])[0]["status"], "Declined")

    def test_empty_title_uses_the_issue_number(self):
        issue = self.issue(45, "[Game request] ", 0, "request")
        self.assertEqual(generate.build_requests([issue])[0]["name"], "Request #45")

    @patch("sys.stderr")
    @patch.object(generate, "github_pages")
    def test_empty_list_is_distinct_from_failed_lookup(self, fetch, stderr):
        fetch.return_value = []
        self.assertEqual(generate.game_requests(), [])
        fetch.return_value = [{}]
        self.assertIsNone(generate.game_requests())
        fetch.side_effect = subprocess.CalledProcessError(1, "gh")
        self.assertIsNone(generate.game_requests())
        self.assertTrue(stderr.write.called)


@unittest.skipUnless(find_spec("PIL"), "Steam artwork checks use Pillow on the release machine")
class SteamArtworkTests(unittest.TestCase):
    @staticmethod
    def jpeg(size):
        from PIL import Image

        data = BytesIO()
        Image.new("RGB", size).save(data, "JPEG")
        return data.getvalue()

    def test_checks_the_actual_steam_background(self):
        with patch.object(generate, "urlopen", return_value=BytesIO(self.jpeg((1920, 620)))) as fetch:
            self.assertTrue(generate.has_steam_hero(52))
            fetch.assert_called_once_with(generate.STEAM + "52/library_hero.jpg", timeout=5)

    @patch("sys.stderr")
    def test_missing_broken_or_unsuitable_image_is_not_featured(self, stderr):
        for data in (b"<html>Not found</html>", self.jpeg((460, 215)), self.jpeg((1920, 1080)),
                     self.jpeg((1920, 620))[:-100]):
            with self.subTest(length=len(data)), patch.object(generate, "urlopen", return_value=BytesIO(data)):
                self.assertFalse(generate.has_steam_hero(52))
        with patch.object(generate, "urlopen", side_effect=TimeoutError):
            self.assertFalse(generate.has_steam_hero(52))
        self.assertTrue(stderr.write.called)


class SyncTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.run = Path(temp.name)
        self.row = release(body=f"![cover]({generate.STEAM}52/header.jpg)\n#### Game")
        assets = {a["name"]: a["id"] for a in self.row["assets"]}
        current = {key: value for key, value in assets.items() if key.startswith("01.")}
        self.evidence = {
            "expected": {"tag": "Game", "id": 123, "assets": assets, "body": self.row["body"]},
            "plan": {key: {"path": "private-folder"} for key in current},
            "verified": {"tag": "Game", "id": 123, "packages": current},
        }
        for key in self.evidence:
            self.write_evidence(key)

    def write_evidence(self, key):
        (self.run / (key + ".json")).write_text(json.dumps(self.evidence[key]), encoding="utf-8")

    @patch.object(generate, "has_steam_hero", return_value=True)
    def test_new_title_uses_header_and_keeps_evidence_private(self, check):
        games = []
        generate.sync_release(games, [self.row], self.run, engine="Unity", loader="BepInEx 5")
        self.assertEqual(games, [game(steam=52, hero=True)])
        entry, = generate.build_catalog(games, [self.row])
        self.assertEqual(entry["hero"], generate.STEAM + "52/library_hero.jpg")
        generate.sync_release(games, [self.row], self.run)
        check.assert_called_once_with(52)
        self.assertNotIn("private-folder", generate.catalog_text(games))

    @patch.object(generate, "has_steam_hero", return_value=False)
    def test_explicit_app_id_wins_over_header(self, check):
        games = []
        generate.sync_release(games, [self.row], self.run, name="Game II", engine="Unity",
                              loader="BepInEx 5", steam=56)
        check.assert_called_once_with(56)
        self.assertEqual(games, [game(name="Game II", steam=56)])
        entry, = generate.build_catalog(games, [self.row])
        self.assertEqual(entry["cover"], generate.STEAM + "56/header.jpg")
        self.assertEqual(entry["hero"], "")

    @patch.object(generate, "has_steam_hero")
    def test_non_steam_title_and_existing_selections_skip_the_lookup(self, check):
        self.row["body"] = self.evidence["expected"]["body"] = "#### Game"
        self.write_evidence("expected")
        games = []
        generate.sync_release(games, [self.row], self.run, engine="Unity", loader="BepInEx 5")
        self.assertNotIn("hero", games[0])
        for metadata in ({}, {"hero": False}, {"hero": True}, {"artwork": False}):
            games = [game(**metadata)]
            generate.sync_release(games, [self.row], self.run)
            self.assertEqual(games, [game(**metadata)])
        check.assert_not_called()

    def test_update_shared_tag_changes_only_package_ids(self):
        games = [game(packages=[10]), game(name="Other", page="Other", steam=88, packages=[10])]
        generate.sync_release(games, [self.row], self.run)
        self.assertEqual(games, [game(), game(name="Other", page="Other", steam=88)])
        with self.assertRaises(ValueError):
            generate.sync_release(games, [self.row], self.run, steam=90)

    def test_reject_changed_public_release_or_incomplete_plan(self):
        for change in ({"id": 456}, {"body": "Edited"}, {"assets": self.row["assets"][:-1]}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                generate.sync_release([game()], [dict(self.row, **change)], self.run)
        self.evidence["plan"].pop("01.Linux.zip")
        self.write_evidence("plan")
        with self.assertRaises(ValueError):
            generate.sync_release([game()], [self.row], self.run)

    def test_require_matching_verified_evidence(self):
        original = self.evidence["verified"]
        swapped = {"01.Linux.zip": 11, "01.Windows.zip": 12}
        for change in ({"id": 456}, {"tag": "Elsewhere"}, {"packages": swapped},
                       {"packages": {"01.Linux.zip": 12}}):
            self.evidence["verified"] = dict(original, **change)
            self.write_evidence("verified")
            with self.subTest(change=change), self.assertRaises(ValueError):
                generate.sync_release([game()], [self.row], self.run)
        (self.run / "verified.json").unlink()
        with self.assertRaises((ValueError, FileNotFoundError)):
            generate.sync_release([game()], [self.row], self.run)

    def test_build_waits_for_sync_then_publishes_only_the_public_catalog(self):
        games = [game(packages=[10])]
        catalog, readme, output = self.run / "games.json", self.run / "README.md", self.run / "out"
        catalog.write_text(generate.catalog_text(games), encoding="utf-8")
        readme.write_text(generate.render_readme(f"{START}\n{END}\n", games), encoding="utf-8")
        history = self.run / "downloads.json"
        history.write_text('{"Game": {"prior": 2100, "approximate": true}}', encoding="utf-8")
        build = ["generate.py", "build", "--output", str(output)]
        with patch.object(generate, "CATALOG", catalog), patch.object(generate, "README", readme), \
                patch.object(generate, "HISTORY", history), patch.object(generate, "build_mods", return_value=[]), \
                patch.object(generate, "releases", return_value=[self.row]), patch("builtins.print"), \
                patch.object(generate, "github_pages", return_value=[]) as requests, \
                patch.object(generate, "pinned_projects", return_value=[]) as pins:
            with patch("sys.argv", build + ["--defer-pending"]):
                generate.main()
            self.assertFalse((output / "games.js").exists())
            with patch("sys.argv", ["generate.py", "sync", "--run", str(self.run)]):
                generate.main()
            self.assertEqual(generate.read_json(catalog), [game()])
            pins.assert_not_called()
            requests.assert_not_called()
            with patch("sys.argv", build):
                generate.main()
            pins.assert_called_once_with()
            requests.assert_called_once_with("issues", state="open", labels="request")
            self.assertEqual(generate.read_json(output / "requests.json"), [])
            self.assertNotIn("<!-- pinned projects -->", (output / "index.html").read_text(encoding="utf-8"))
            payload = (output / "games.js").read_text(encoding="utf-8")
            entry, = json.loads(payload.removeprefix("const games = ").strip().removesuffix(";"))
            self.assertEqual(entry["downloads"], 2137)
            self.assertTrue(entry["approximate"])
            badge = (output / "downloads" / "Game.svg").read_text(encoding="utf-8")
            self.assertIn("<title>≈2,137 downloads</title>", badge)
            self.assertIn(">≈2,137</text>", badge)
            self.assertNotIn("packages", entry)
            self.assertNotIn("private-folder", payload)
            detail = (output / "releases" / "Game.js").read_text(encoding="utf-8")
            self.assertIn("Wider menus.", detail)
            data = json.loads(detail.split(" = ",1)[1].strip().removesuffix(";"))
            self.assertNotIn("999.old.zip", [item["name"] for item in data["files"]])
            self.assertEqual([item["name"] for item in data["archive"]], ["999.old.zip"])
            self.assertTrue(data["archive"][0]["url"].endswith("/Game/999.old.zip"))
            self.assertNotIn("private-folder", detail)


if __name__ == "__main__":
    unittest.main()
