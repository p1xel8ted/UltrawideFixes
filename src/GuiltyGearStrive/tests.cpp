#include "WalkArea.h"
#include <cassert>

int main()
{
    using namespace WalkArea;
    bool local[256]{};
    const int confirmed[] = {3, 6, 8, 12, 15, 19, 26, 28, 29};
    for (int mode : confirmed) local[mode] = true;
    for (int mode = 0; mode < 256; ++mode)
        for (int from = 0; from < 256; ++from)
        {
            bool team = mode == 28 || mode == 29;
            Session s{mode, from, 0, team, false, false, false};
            assert(Offline(s) == (local[mode] && (from == 14 || local[from])));
            s.team = !team;
            assert(!Offline(s));
        }
    for (int mode : confirmed)
        for (int route = 0; route < 256; ++route)
            for (int flags = 0; flags < 8; ++flags)
            {
                Session s{mode, 14, route, mode >= 28, bool(flags & 1), bool(flags & 2), bool(flags & 4)};
                assert(Offline(s) == (!flags && (route == 0 || route == 1 || route == 4)));
            }
    // Simulate a mode change before the previous battle has torn down.
    Session s{8, 14, 0, false, false, false, false};
    assert(Offline(s));
    s.standby = true;
    assert(!Offline(s));
    s = {22, 8, 0, false, true, false, false};
    assert(!Offline(s));
    s = {6, 14, 0, false, true, false, false};
    assert(!Offline(s));
    s.networkBattle = false;
    assert(Offline(s));
    s = {23, 6, 0, false, false, true, false};
    assert(!Offline(s));
    s.mode = 6;
    assert(!Offline(s));
    s.replay = false;
    assert(Offline(s));
    assert(!Percent("0", "100") && !Percent("1", "0"));
    assert(!Percent("01", "100") && !Percent("1", "101") && !Percent("1", "-1"));
    assert(!Percent("1", "25x") && Percent("1", "25") == 25);
    Bounds camera{2001000, 3537000}, stage{1600000, 4800000};
    auto check = [&](int w, int h, int p, int left, int right) {
        auto result = Expand(camera, stage, w, h, p);
        assert(result.left == left && result.right == right);
        auto mirror = Expand({-camera.right, -camera.left}, {-stage.right, -stage.left}, w, h, p);
        assert(mirror.left == -right && mirror.right == -left);
    };
    check(1600, 900, 100, camera.left, camera.right);
    check(1920, 1200, 100, camera.left, camera.right);
    check(3200, 0, 100, camera.left, camera.right);
    check(3200, 600, 0, camera.left, camera.right);
    check(2520, 1080, 100, 1761000, 3777000);
    check(3200, 900, 25, 1809000, 3729000);
    check(3200, 600, 25, 1617000, 3921000);
    check(3200, 600, 100, stage.left, stage.right);
}
