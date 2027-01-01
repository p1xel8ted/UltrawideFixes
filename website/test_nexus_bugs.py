import unittest
from unittest.mock import patch
import tempfile
from pathlib import Path
from types import SimpleNamespace
import nexus_bugs as n


class NexusTests(unittest.TestCase):
    def setUp(self):
        self.b = dict(id="12", is_private=False, status="fixed", title="A bug @someone",
                      created_at="2026-02-01", description="hello\n~~~\n@foo\nC:\\Users\\Test\\Mods",
                      mod=dict(game=dict(domain_name="abc"), game_scoped_id="1",
                               id="55", name="Test", status="published"))
        self.r = dict(pages={"mod:abc/1": dict(uid="55", project="a")},
                      projects={"a": dict(repository=n.GAME)})

    def test_eligibility(self):
        self.assertEqual(n.route(self.b, self.r), n.GAME)
        for flag in (True, None, 0, "false"):
            self.assertIsNone(n.route(dict(self.b, is_private=flag), self.r))
        for changes in ({"status": "hidden"}, {"id": "56"}):
            self.assertIsNone(n.route(dict(self.b, mod={**self.b["mod"], **changes}), self.r))
        self.r["projects"]["a"]["repository"] = "unknown/test"
        self.assertIsNone(n.route(self.b, self.r))
        self.assertEqual(n.summary([dict(self.b, is_private=True)]), {"abc/1": {"fixed": 1, "private": 1}})

    def test_draft(self):
        issue = n.draft(self.b)
        self.assertNotIn("@", str(issue))
        self.assertNotIn("Users", str(issue))
        self.assertIs(n.match(self.b, [dict(issue, state="closed")])["body"], issue["body"])
        self.assertIsNone(n.match(dict(self.b, id="13"), [issue]))

    def test_restart(self):
        with tempfile.TemporaryDirectory() as folder:
            work = Path(folder)
            props = work / "key.xml"
            props.write_text("<P><NexusModsApiKey>fake</NexusModsApiKey></P>")
            args = SimpleNamespace(props=props, work=work, upload=False, publish=True)
            issues = []
            calls = []
            def github(path, method="GET", data=None):
                if path == "user":
                    return {"id": 10510767}
                calls.append(method)
                if method == "POST":
                    issues.append(dict(data, state="open", number=8, user={"id": 10510767}))
                    raise TimeoutError()
                return {}
            detail = {"data": dict(self.b, is_private=True)}
            with patch.object(n, "reports", return_value=[self.b]), patch.object(n, "gh", github), \
                    patch.object(n, "existing", lambda repo: issues), \
                    patch.object(n, "request", lambda url, *x: self.r if url == n.REGISTRY else detail):
                n.run(args)
                self.assertEqual(calls, [])
                detail["data"] = self.b
                with self.assertRaises(TimeoutError):
                    n.run(args)
                n.run(args)
                n.run(args)
                self.assertEqual(calls, ["POST", "PATCH"])
