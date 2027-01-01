import unittest
from source_inventory import inventory


class InventoryTests(unittest.TestCase):
    def test_matches_are_game_specific(self):
        files = ["Sun Haven/Common/Common.csproj", "Moonlighter/Common/Common.csproj",
                 "Moonlighter/Shared/Shared.csproj", "Vortex Extensions/Moonlighter/index.js"]
        mods = [{"domain":"moonlighter", "name":"Common"}]
        result = list(inventory("Game-Mods", files, mods))
        self.assertEqual(result, [("Project","Common","Sun Haven/Common"),
                                  ("Extension","Moonlighter Vortex Extension","Vortex Extensions/Moonlighter")])

    def test_alias_and_archived_project(self):
        paths = ["src/INeedSticks/INeedSticks.csproj", "src/_archive/Old/Old.csproj"]
        mods = [{"domain":"graveyardkeeper", "name":"I Neeeed Sticks"}]
        self.assertEqual(list(inventory("Graveyard-Keeper-Mods", paths, mods)),
                         [("Archived","Old","src/_archive/Old")])
