#pragma once
#include <cstring>

namespace WalkArea
{
    inline int Percent(const char* enabled, const char* value)
    {
        if (strcmp(enabled, "1") != 0) return 0;
        int result = 0;
        for (; *value; ++value)
        {
            if (*value < '0' || *value > '9') return 0;
            result = result * 10 + *value - '0';
            if (result > 100) return 0;
        }
        return result;
    }

    inline bool Offline(int mode, int previous, int network)
    {
        // Local Training entered from the main menu. Waiting in a lobby
        // can also select Training, so checking the current mode alone is unsafe.
        return mode == 8 && previous == 14 && network == 0;
    }

    struct Bounds { int left, right; };

    inline Bounds Expand(Bounds camera, Bounds stage, int width, int height, int percent)
    {
        if (percent <= 0 || percent > 100 || height <= 0 || width <= 0 ||
            width > 65536 || height > 65536 || width * 9 <= height * 16 ||
            stage.left < -100000000 || stage.right > 100000000 ||
            camera.left < stage.left || camera.right > stage.right || camera.left >= camera.right)
            return camera;

        long long extra = (long long)(camera.right - camera.left) * (width * 9 - height * 16)
            * percent / (3200LL * height);
        return { extra >= camera.left - stage.left ? stage.left : camera.left - (int)extra,
                 extra >= stage.right - camera.right ? stage.right : camera.right + (int)extra };
    }
}
