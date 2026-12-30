import unittest

from readme import END, START, render_readme


class ReadmeTests(unittest.TestCase):
    def setUp(self):
        self.original = f"Banner\n{START}\nold\n{END}\nCredits\n"
        self.games = [
            {"name": "Beta", "tag": "one", "retired": "See replacement"},
            {"name": "alpha", "tag": "one"},
            {"name": "A Game", "tag": "A"},
            {"name": "2 Games", "tag": "2"},
        ]

    def test_order_and_shared_tag(self):
        text = render_readme(self.original, self.games)
        self.assertIn("## 4 games", text)
        self.assertIn("[0–9](#numbers) · [A](#a) · [B](#b)", text)
        self.assertLess(text.index("[A Game]"), text.index("[alpha]"))
        self.assertEqual(text.count("/releases/tag/one)"), 2)
        self.assertEqual(text.count("https://p1xel8ted.github.io/UltrawideFixes/downloads/one.svg"), 2)
        self.assertIn("Download totals include previous versions.", text)
        self.assertEqual(text.count("(retired)"), 1)
        self.assertIn("[Beta](https://github.com/p1xel8ted/UltrawideFixes/releases/tag/one) (retired)", text)

    def test_only_the_marked_section_changes(self):
        for newline in ("\n", "\r\n"):
            with self.subTest(newline=newline):
                original = self.original.replace("\n", newline)
                text = render_readme(original, self.games)
                self.assertTrue(text.startswith("Banner" + newline + START))
                self.assertTrue(text.endswith(END + newline + "Credits" + newline))
                self.assertNotIn("old", text)
                self.assertEqual(text, render_readme(text, self.games[::-1]))
                self.assertEqual(text, text.replace("\r\n", "\n").replace("\n", newline))

    def test_no_silent_replacement_on_invalid_input(self):
        for invalid in ("", START, END, END + START, self.original + END, START + self.original):
            with self.assertRaises(ValueError):
                render_readme(invalid, self.games)
        with self.assertRaises(ValueError):
            render_readme(self.original, [])

    def test_escape_game_titles_and_tags(self):
        game = {"name": "[A] | <title>", "tag": "a#b"}
        text = render_readme(self.original, [game])
        self.assertIn("[Other](#other)", text)
        self.assertIn(r"[\[A\] \| &lt;title&gt;]", text)
        self.assertIn("/releases/tag/a%23b)", text)
        self.assertIn("/downloads/a%23b.svg)", text)


if __name__ == "__main__":
    unittest.main()
