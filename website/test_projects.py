from html.parser import HTMLParser
import json
from pathlib import Path
import subprocess
import unittest
from unittest.mock import patch

import projects
from generate import render_detail


def repo(name, description=None, visibility="PUBLIC"):
    return {"nameWithOwner": name, "description": description, "visibility": visibility}


class ProjectTests(unittest.TestCase):
    def render(self, *nodes):
        return projects.render_projects("<!-- pinned projects -->", nodes)

    def test_follows_pin_order_and_removals(self):
        first = repo("p1xel8ted/Sun-Haven-Mods")
        second = repo("p1xel8ted/Game-Mods")
        response = {"data": {"user": {"pinnedItems": {"nodes": [first, second]}}}}
        with patch("subprocess.check_output", return_value=json.dumps(response)):
            result = self.render(*projects.pinned_projects())
        self.assertLess(result.index("Sun Haven Mods"), result.index("Game Mods"))
        reversed_result = self.render(second, first)
        self.assertLess(reversed_result.index("Game Mods"), reversed_result.index("Sun Haven Mods"))
        self.assertNotIn("Sun Haven Mods", self.render(second))
        self.assertEqual(self.render(), "")

    def test_excludes_collection_and_nonpublic_projects(self):
        self.assertEqual(self.render(
            repo("p1xel8ted/ultrawidefixes"), repo("user/private", visibility="PRIVATE"),
            repo("org/internal", visibility="INTERNAL"), None, {}, repo('user/name"'), repo("user/.."),
        ), "")

    def test_new_pins_use_public_metadata_and_local_icon(self):
        result = self.render(repo("other/New-Project", "<script> & text"), repo("user/NoDescription"))
        self.assertIn('href="https://github.com/other/New-Project"', result)
        self.assertIn("New-Project<small>&lt;script&gt; &amp; text</small>", result)
        self.assertIn("NoDescription</span>", result)
        self.assertEqual(result.count("assets/projects/generic.svg"), 2)

    def test_custom_icons_and_titles_always_use_the_github_description(self):
        for path, (title, icon) in projects.LABELS.items():
            with self.subTest(path=path):
                result = self.render(repo(path, "New & updated"))
                self.assertIn(f"{title}<small>New &amp; updated</small>", result)
                self.assertIn(f"assets/projects/{icon}.svg", result)
                self.assertNotIn("<small>", self.render(repo(path)))

    def test_project_artwork_is_packaged(self):
        icons = Path(__file__).parent / "public" / "assets" / "projects"
        for icon in {"generic"} | {icon for _, icon in projects.LABELS.values()}:
            self.assertTrue((icons / f"{icon}.svg").is_file(), icon)

    def test_in_page_links_stay_in_the_current_tab(self):
        page = (Path(__file__).parent / "public" / "index.html").read_text(encoding="utf-8")
        targets = []
        links = []

        class LinkParser(HTMLParser):
            def handle_starttag(self, tag, attrs):
                if tag == "base":
                    targets.append(dict(attrs).get("target"))
                elif tag == "a":
                    links.append(dict(attrs))

        LinkParser().feed(projects.render_projects(render_detail(page, "fixes"), [repo("other/New-Project")]))
        self.assertEqual(targets, ["_blank"])
        self.assertTrue(any(link.get("id") == "release" for link in links))
        self.assertTrue(any(link.get("href") == "#top" for link in links))
        for link in links:
            expected = "_self" if link.get("href", "").startswith(("#", "/#", "/mods/", "/games/", "/tools/", "/UltrawideFixes/manage/", "/UltrawideFixes/whats-new/")) else "_blank"
            self.assertEqual(link.get("target", targets[0]), expected, link)

    def test_profiles_are_available_without_pins(self):
        public = Path(__file__).parent / "public"
        page = projects.render_projects((public / "index.html").read_text(encoding="utf-8"), [])
        profiles = page.split('<div id="profileLinks">', 1)[1].split("</div>", 1)[0]
        for icon, url in {
            "nexusmods": "https://www.nexusmods.com/profile/p1xel8ted/mods",
            "linktree": "https://linktr.ee/p1xel8ted",
            "kofi": "https://ko-fi.com/F2F2DI3WA",
            "patreon": "https://www.patreon.com/p1xel8ted",
            "githubsponsors": "https://github.com/sponsors/p1xel8ted",
        }.items():
            self.assertIn(f'href="{url}" target="_blank" rel="noopener noreferrer"', profiles)
            asset = f"assets/profiles/{icon}.svg"
            self.assertIn(f'src="{asset}"', profiles)
            self.assertTrue((public / asset).is_file())

    @patch("sys.stderr")
    def test_api_errors_and_timeouts_leave_the_library_available(self, stderr):
        for payload in [b'invalid', b'{"data":{"user":null}}', b'{"errors":[{}],"data":{}}']:
            with patch("subprocess.check_output", return_value=payload):
                self.assertEqual(projects.pinned_projects(), [])
        with patch("subprocess.check_output", side_effect=subprocess.TimeoutExpired("gh", 20)):
            self.assertEqual(projects.pinned_projects(), [])
        self.assertTrue(stderr.write.called)
