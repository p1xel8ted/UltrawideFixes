import unittest
from unittest.mock import patch

from steam_history import collect, updates


class SteamHistoryTests(unittest.TestCase):
    def test_update_posts(self):
        def event(gid, title, kind=12, **changes):
            data = dict(gid=gid, appid=1, published=1, event_type=kind, event_name=title, rtime32_start_time=10)
            return {**data, **changes}

        events = [
            event(1, "Patch 1.3"), event(1, "Patch 1.3"), event(2, "Version 1.4", 13),
            event(3, "Patch 1.6 coming soon", 13), event(4, "New content", 14),
            event(5, "Patch 1.6 beta"), event(6, "Sale", 28), event(7, "Patch 1", appid=2),
            event(8, "Update", hidden=1), event(9, "Patch", rtime32_start_time=30),
        ]
        self.assertEqual([p[1] for p in updates(events, "1", 20)], ["4","2","1"])

    @patch("steam_history.get")
    def test_preserve_old_data_on_outage_and_track_build_changes(self, get):
        previous = dict(builds=[[100, 11]], newsAt=99, posts=[])
        get.side_effect = [OSError(), OSError()]
        self.assertEqual(collect("1", previous, 100000)[1], previous)
        public = dict(buildid="12", timeupdated="90000")
        get.side_effect = [OSError(), {"data":{"1":{"depots":{"branches":{"public":public}}}}}]
        self.assertEqual(collect("1", previous, 100000)[1]["builds"], [[90000,12],[100,11]])
