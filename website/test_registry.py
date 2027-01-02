import unittest

from registry import build_registry, follow_pages, lookup


def fix(page="Game", **changes):
    row = dict(page=page, tag="Shared", name=page, engine="Unity", loader="BepInEx", packages=[1, 2])
    return {**row, **changes}


def mod(domain="example", number=1, **changes):
    row = dict(domain=domain, id=number, name="Mod", game="Game", uid=str(number), version="2.1",
               updated="2026-06-01T00:00:00Z")
    return {**row, **changes}


def build(games, mods):
    library = [dict(page=g["page"], name=g["name"], updated="2026-05-01T00:00:00Z") for g in games]
    releases = {"Shared": dict(assets=[
        dict(id=1, name="01.Game_v1.2.3_Windows.zip"),
        dict(id=2, name="01.Game_1.2.2.MacOS.7z"),
        dict(id=3, name="999.Old_v1.2.1.zip"),
    ])}
    return build_registry(games, library, releases, mods)


class RegistryTests(unittest.TestCase):
    def test_external_link_is_not_a_local_project(self):
        entry = mod(requirements=[["API", "Optional", None]],
                    requirementUrls={"API": "https://example.org/API"})
        page = build([], [entry])["pages"]["mod:example/1"]
        self.assertEqual(page["requirements"], [
            dict(name="API", notes="Optional", url="https://example.org/API")
        ])

    def test_shared_release_and_dual_distribution_keep_independent_pages(self):
        data = build([fix(nexusMod="example/1"), fix("Other")],
                     [mod(ultrawidePage="Game", hasDescription=True), mod("other")])
        entry = lookup(data, "mod:example/1")
        self.assertEqual(entry, lookup(data, "fix:Game"))
        self.assertEqual(entry, lookup(data, "Game"))
        self.assertEqual(entry["pages"], ["Game", "mod:example/1"])
        self.assertEqual(lookup(data, "Other")["pages"], ["Other"])
        self.assertEqual(lookup(data, "mod:other/1")["pages"], ["mod:other/1"])
        self.assertEqual(len(follow_pages(data)), 4)
        pages = entry["distributions"]
        self.assertEqual([a["version"] for a in pages["Game"]["packages"]], ["1.2.3", "1.2.2"])
        nexus = pages["mod:example/1"]
        self.assertEqual(nexus["version"], "2.1")
        self.assertFalse(nexus["listed"])
        self.assertEqual(nexus["description"], "/UltrawideFixes/descriptions/example/1.json")
        self.assertTrue(nexus["url"].endswith("/mods/?mod=example%2F1"))

    def test_external_download_is_a_link_not_an_alias(self):
        game = fix(external="https://www.nexusmods.com/example/mods/1", packages=[])
        data = build([game], [mod()])
        self.assertEqual(data["pages"]["Game"]["downloadPage"], "mod:example/1")
        self.assertEqual(data["projects"]["fix:Game"]["status"], "external")
        self.assertTrue(data["pages"]["mod:example/1"]["listed"])
        self.assertEqual(lookup(data, "mod:example/1")["id"], "mod:example/1")

    def test_dependencies_resolve_by_domain_and_listing_even_when_later_or_aliased(self):
        requirements = [["Pack", "Required", 2], ["Other author", "", 3], ["DLC", "", None]]
        data = build([fix(nexusMod="example/2")], [mod(requirements=requirements), mod("other", 2), mod(number=2)])
        pack, other, dlc = data["pages"]["mod:example/1"]["requirements"]
        self.assertEqual(pack["project"], "fix:Game")
        self.assertEqual(lookup(data, "mod:example/2")["requiredBy"], ["mod:example/1"])
        self.assertEqual(lookup(data, "mod:other/2")["requiredBy"], [])
        self.assertNotIn("project", other)
        self.assertTrue(other["url"].endswith("/example/mods/3"))
        self.assertNotIn("url", dlc)

    def test_missing_nexus_data_never_creates_phantom_pages(self):
        data = build([fix(nexusMod="example/1", retired="Replaced")], [])
        self.assertEqual(list(data["pages"]), ["Game"])
        self.assertEqual(data["projects"]["fix:Game"]["status"], "retired")
        self.assertEqual(data["projects"]["tool:BepInExPackager"]["pages"], [])
        self.assertEqual(len(follow_pages(data)), 1)

    def test_unknown_fields_and_unpublished_descriptions_do_not_leak(self):
        data = build([], [mod(source="/private", readme="draft", path="local", summary="private")])
        self.assertIsNone(data["pages"]["mod:example/1"]["description"])
        for value in ("private", "draft", "local"):
            self.assertNotIn(value, str(data))

    def test_extensions_join_the_target_game_without_changing_the_nexus_category(self):
        data = build([], [mod("site", 833, game="Modding Tools"), mod("godsworn", game="Godsworn")])
        extension = lookup(data, "mod:site/833")
        self.assertEqual((extension["game"], extension["steam"], extension["loader"]), ("Godsworn", 1328990, "Vortex"))
        self.assertEqual(follow_pages(data)[0]["game"], "Modding Tools")

    def test_extensions_without_other_listings_keep_their_target_game(self):
        for number, game, steam in [
            (571, "Graveyard Keeper", 599140),
            (580, "Roots of Pacha", 1245560),
            (663, "Potion Permit", 1337760),
            (833, "Godsworn", 1328990),
            (1022, "Cult of the Lamb", 1313140),
        ]:
            with self.subTest(number=number):
                data = build([], [mod("site", number, game="Modding Tools")])
                extension = lookup(data, f"mod:site/{number}")
                self.assertEqual(extension["game"], game)
                self.assertEqual(extension["steam"], steam)
                self.assertEqual(extension["repository"], "p1xel8ted/Game-Mods")
                self.assertEqual(follow_pages(data)[0]["game"], "Modding Tools")

    def test_corrupt_references_are_rejected(self):
        for games, mods in [
            ([fix()], [mod(), mod()]),
            ([fix()], [mod(ultrawidePage="Game")]),
            ([fix(nexusMod="example/1"), fix("Other", nexusMod="example/1")], []),
            ([fix(packages=[99])], []),
            ([fix(nexusMod="sunhaven/1", steam=12)], []),
        ]:
            with self.subTest(games=games, mods=mods), self.assertRaises(ValueError):
                build(games, mods)
