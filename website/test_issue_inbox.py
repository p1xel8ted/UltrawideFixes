import unittest
import issue_inbox as inbox


class IssueTests(unittest.TestCase):
    def setUp(self):
        self.repo = inbox.nexus.GAME
        self.registry = dict(pages={"mod:abc/1":dict(project="a",name="Test",uid="55")},
                             projects={"a":dict(game="ABC",repository=self.repo)})
        self.bug = dict(id="12",status="new",is_private=False,title="Game stops at startup",
                        created_at="2026-12-01",mod=dict(game=dict(domain_name="abc"),id="55",
                        game_scoped_id="1",status="published"))
        self.issue = dict(title="[Test] Game stops at startup",user=dict(id=inbox.nexus.BOT),
                          number=1,body=inbox.nexus.marker(self.bug),state="closed",labels=[],updated_at="2026-12-02")

    def test_trusted_import_and_private_reports(self):
        rows = inbox.collect(self.registry,[self.bug],{self.repo:[self.issue]})
        self.assertEqual(len(rows),1)
        self.assertEqual((rows[0]["state"],rows[0]["status"]),("closed","new"))
        self.bug["is_private"] = True
        row, = inbox.collect(self.registry,[self.bug],{})
        self.assertEqual(row["title"],"")
        self.assertNotIn("startup",str(row))

    def test_untrusted_marker_never_merges(self):
        self.issue["user"]["id"] = 99
        rows = inbox.collect(self.registry,[self.bug],{self.repo:[self.issue]})
        self.assertEqual(len(rows),2)
        self.assertIn(rows[0]["id"], rows[1]["similar"])

    def test_suggestions_and_site_links(self):
        self.issue["body"] = "Page: https://www.p1xel8ted.dev/mods/?mod=abc%2F1"
        rows = inbox.collect(self.registry,[],{self.repo:[self.issue,dict(self.issue,number=2),
            dict(self.issue,number=3,labels=[dict(name="request")])]})
        self.assertEqual(len(rows),2)
        self.assertEqual(rows[0]["page"],"mod:abc/1")
        self.assertEqual(rows[0]["similar"],[rows[1]["id"]])
