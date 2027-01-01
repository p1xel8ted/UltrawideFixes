import unittest

from release_html import render_release


class ReleaseHTMLTests(unittest.TestCase):
    def test_moved_sources(self):
        for old, new in [
            ("UltrawideFixes/tree/main/NierReplicant", "UltrawideFixes/tree/main/src/NierReplicant"),
            ("UltrawideFixes/tree/main/TrainValley", "UltrawideFixes/tree/main/src/TrainValley"),
            ("Godsworn/tree/master/Silence!", "Game-Mods/tree/main/Godsworn/Silence!"),
            ("Godsworn/tree/master/Vortex%20Extension", "Game-Mods/tree/main/Vortex%20Extensions/Godsworn"),
        ]:
            notes = render_release(f'<a href="https://github.com/p1xel8ted/{old}#readme">Source</a>', None)
            self.assertIn(f'https://github.com/p1xel8ted/{new}#readme', notes)

    def test_download_instructions_are_independent_of_layout(self):
        for tag in ("NineSols", None):
            notes = render_release(
                "<ul><li>Grab the latest release from below. "
                "<strong>Ensure you grab the relevant Steam/GamePass version.</strong></li>"
                "<li>\n<p>Grab the latest preferred release from below. Use 7-Zip.</p></li>"
                "<li>Download <code>fix.zip</code> from below.</li>"
                "<li>Grab <code>fix.7z</code> below.</li>"
                "<li>See the screenshots below.</li></ul>", tag)
            self.assertEqual(notes.count('class="archiveStep"'), 2)
            self.assertEqual(notes.count("below"), 1)
            self.assertIn("Use 7-Zip.", notes)
            self.assertIn("Download <code>fix.zip</code>.", notes)
            self.assertIn("See the screenshots below.", notes)

    def test_permanent_links_for_both_styles_of_github_upload(self):
        asset = "aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee"
        signed = f"https://private-user-images.githubusercontent.com/123/456-{asset}.jpg?jwt=temporary"
        block = f'<a href="{signed}"><img src="{signed}" alt="menu" width="860" height="360"></a>'
        for path in ("user-attachments/assets", "p1xel8ted/UltrawideFixes/assets/123"):
            public = f"https://github.com/{path}/{asset}"
            result = render_release(block, "Game", body=f"![menu]({public})")
            self.assertIn(f'href="{public}"', result)
            self.assertIn(f'src="{public}"', result)
            self.assertIn('width="860" height="360"', result)
            self.assertIn('loading="lazy"', result)
            self.assertNotIn("temporary", result)
        self.assertEqual(render_release(block, "Game"), "")

    def test_camo_images_use_canonical_sources_and_keep_independent_links(self):
        camo = "https://camo.githubusercontent.com/example"
        image = f'<img src="{camo}" data-canonical-src="https://img.shields.io/badge/test?x=1&amp;y=2">'
        result = render_release(
            f'<a href="{camo}">{image}</a><a href="https://github.com/project">{image}</a>', "Game")
        self.assertNotIn(camo, result)
        self.assertEqual(result.count("https://img.shields.io/badge/test?x=1&amp;y=2"), 3)
        self.assertEqual(result.count('class="release-badge"'), 2)
        self.assertIn('href="https://github.com/project" target="_blank" rel="noopener noreferrer"', result)

    def test_headings_and_nested_screenshot_groups(self):
        image = '<img src="https://github.com/example.jpg">'
        result = render_release(
            f'{image}<a href="#screenshots">Jump</a><h2>Screen<em>shots</em></h2>'
            f'<h3>21:9</h3>{image}<h3>32:9</h3>{image}<h2>Settings</h2>{image}<h2>Settings</h2>', "Game")
        self.assertEqual(result.count('class="release-banner"'), 1)
        self.assertEqual(result.count('class="release-shot"'), 2)
        self.assertIn('href="#release-screenshots" target="_self"', result)
        self.assertIn('<h2 id="release-screenshots">Screen<em>shots</em></h2>', result)
        self.assertIn('id="release-settings-1"', result)

    def test_disabled_artwork_keeps_the_text_and_guide(self):
        result = render_release('<a href="https://github.com/photo"><img src="https://github.com/photo"></a>'
                                '<p>Read the <a href="/team/guide">guide</a>.</p>', "Game", artwork=False)
        self.assertNotIn("photo", result)
        self.assertIn('href="https://github.com/team/guide"', result)
        self.assertIn(">guide</a>", result)

    def test_keep_tables_details_and_code(self):
        html = ('<details open><summary>Commands</summary>'
                '<table><thead><tr><th>Key</th></tr></thead><tbody><tr><td align="right"><kbd>F5</kbd>'
                '</td></tr></tbody></table><pre><code>&lt;hello&gt; &amp; world</code></pre></details>')
        self.assertEqual(render_release(html, "Game"), html)

    def test_unsafe_attributes_and_embedded_code_do_not_survive(self):
        result = render_release(
            '<script>ignored()</script><style>ignored</style><form><input></form>'
            '<p id="cards" class="mark" style="color:red" onclick="ignored()">Message</p>'
            '<a href="javascript:ignored()">Text</a><a href="data:text/html,ignored">Other</a>'
            '<img src="file:///ignored"><iframe src="https://example.org">ignored</iframe>'
            '<img src="https://github.com/photo" alt="&quot;&lt;b&gt;" onerror="ignored()">', "Game")
        self.assertEqual(result, '<p>Message</p>TextOther<img src="https://github.com/photo" '
                                 'alt="&quot;&lt;b&gt;" class="release-banner" loading="lazy">')
