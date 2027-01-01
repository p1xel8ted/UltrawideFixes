import hashlib
import io
import unittest
from unittest.mock import patch
from urllib.error import HTTPError
from urllib.request import Request

import catalog_audit as audit


class CatalogueTests(unittest.TestCase):
    @patch("catalog_audit.nexus.catalog")
    def test_nexus_identity_and_version(self, catalog):
        catalog.return_value = [dict(domain="game", id=1, uid="33", version="2")]
        url = "https://www.nexusmods.com/game/mods/1"
        a = audit.Audit([], [])
        a.check_nexus({"mod:game/1": dict(nexus=url, uid="33", version="1")})
        a.queue("one", url + "/")
        self.assertFalse(a.jobs)
        self.assertEqual(a.findings[0]["level"], "review")
        a.queue("two", url + "2")
        self.assertEqual(len(a.jobs), 1)

    def test_package_checks(self):
        blob = b"PK\x03\x04data"
        digest = "sha256:" + hashlib.sha256(blob).hexdigest()
        self.assertIsNone(audit.archive(io.BytesIO(blob), "test.zip", len(blob), digest))
        for data in (blob[:-1], blob+b".", blob[:-1]+b"!", b"<html>"):
            self.assertEqual(audit.archive(io.BytesIO(data), "test.zip", len(blob), digest)[0], "error")
        self.assertIsNone(audit.archive(io.BytesIO(audit.MAGIC[".7z"]), "test.7z", 6, None))

    def test_loader_channels(self):
        self.assertEqual(audit.outdated("5.4.9", ["6.0.0", "v5.4.10", "v5.5-pre"]), "v5.4.10")
        self.assertIsNone(audit.outdated("BE-668", ["6.0.0"]))
        self.assertIsNone(audit.outdated("5.4.9", ["5.4.9.0", "6.0.0"]))

    def test_parked_download(self):
        a = audit.Audit([dict(tag_name="game", draft=False, prerelease=False,
                              assets=[dict(name="01.test.zip", id=1)])], [])
        page = dict(tag="game", packages=[dict(name="01.test.zip", id=1)])
        a.packages("game", page, dict(retired="retired", files=[]))
        self.assertFalse(a.findings)
        page["packages"][0]["id"] = 2
        a.packages("game", page, dict(retired="retired", files=[]))
        self.assertEqual(a.findings[0]["level"], "error")

    def test_guidance_and_requirements(self):
        a = audit.Audit([], [])
        page = dict(nexus="https://www.nexusmods.com", name="Test",
                    requirements=[dict(name="Helper 1.1", page="dep"), dict(name="Missing", page="unknown")])
        a.page("test", page, {"dep": dict(version="1.2")}, {"html": "999.old.zip"}, [None])
        self.assertEqual(len(a.findings), 5)
        self.assertTrue(all(f["level"] == "review" for f in a.findings))

    @patch("catalog_audit.time.sleep")
    @patch("catalog_audit.fetch")
    def test_blocked_requests_are_not_broken_links(self, fetch, sleep):
        for code, expected in [(404, "error"), (410, "error"), (403, "unknown"), (429, "unknown"), (503, "unknown")]:
            fetch.side_effect = HTTPError("https://example.org", code, "", {}, None)
            self.assertEqual(audit.check(("https://example.org", "link", ()))[0], expected)

    def test_unsafe_redirects(self):
        for url in ("https://127.0.0.1/", "https://[::1]/", "file:///tmp/x", "https://user@example.org/"):
            with self.assertRaises(ValueError):
                audit.public(url)

    @patch("catalog_audit.public")
    def test_redirect_preserves_head(self, public):
        request = Request("https://example.org", method="HEAD")
        redirected = audit.Redirect().redirect_request(request, None, 302, "", {}, "https://example.org/new")
        self.assertEqual(redirected.get_method(), "HEAD")
        public.assert_called_once_with("https://example.org/new")

    def test_link_deduplication(self):
        a = audit.Audit([], [])
        a.queue("one", "https://example.org/#one")
        a.queue("two", "https://example.org/#two")
        self.assertEqual(list(a.jobs.values()), [{"one", "two"}])
