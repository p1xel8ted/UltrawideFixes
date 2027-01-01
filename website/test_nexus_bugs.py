import unittest
from unittest.mock import patch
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
        issues = []
        calls = []

        def github(path, method="GET", data=None):
            calls.append(method)
            if method == "POST":
                issues.append(dict(data, state="open", number=8, user={"id": n.BOT}))
                raise TimeoutError()
            issues[0].update(data)

        def run(repo=n.GAME, publish=True):
            return n.import_reports([self.b], self.r, repo, {}, publish)

        with patch.object(n, "gh", github), patch.object(n, "existing", lambda repo: issues), \
                patch.object(n, "request") as read:
            self.assertEqual(run("p1xel8ted/UltrawideFixes"), {})
            self.assertEqual(run(publish=False), {"pending": 1})
            read.assert_not_called()
            read.return_value = {"data": dict(self.b, is_private=True)}
            self.assertEqual(run(), {"changed": 1})
            self.assertEqual(calls, [])
            read.return_value = {"data": self.b}
            with self.assertRaises(TimeoutError):
                run()
            self.assertEqual(run(), {"finalized": 1})
            self.assertEqual(issues[0]["state"], "closed")
            issues[0]["state"] = "open"
            self.assertEqual(run(), {"matched": 1})
            self.assertEqual(calls, ["POST", "PATCH"])

    def test_existing_owner_issue(self):
        prior = dict(n.draft(self.b), state="closed", user={"id": 10510767})
        with patch.object(n, "existing", return_value=[prior]), patch.object(n, "request") as read:
            self.assertEqual(n.import_reports([self.b], self.r, n.GAME, {}, True), {"matched": 1})
            read.assert_not_called()
