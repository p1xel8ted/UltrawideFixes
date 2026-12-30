#include "WalkArea.h"
#include <cassert>

int main()
{
    using namespace WalkArea;
    for (int mode = 0; mode < 256; ++mode)
        for (int from = 0; from < 256; ++from)
        {
            assert(Offline(mode, from, 0) == (mode == 8 && from == 14));
            assert(!Offline(mode, from, 1));
            assert(!Offline(mode, from, 255));
        }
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
