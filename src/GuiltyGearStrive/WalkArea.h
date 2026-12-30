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

    enum Mode
    {
        Arcade = 3, Versus = 6, Training = 8, Survival = 12, Menu = 14,
        Tutorial = 15, Mission = 19, Combo = 26, Sparring = 28, TeamTutorial = 29
    };

    inline bool LocalMode(int mode)
    {
        switch (mode)
        {
        case Arcade: case Versus: case Training: case Survival:
        case Tutorial: case Mission: case Combo: case Sparring: case TeamTutorial:
            return true;
        default:
            return false;
        }
    }

    struct Session
    {
        int mode, previous, route;
        bool team, networkBattle, replay, standby;
    };

    inline bool Offline(Session s)
    {
        if (!LocalMode(s.mode) || s.networkBattle || s.replay || s.standby) return false;
        // Network Local and Network World (2 and 3) both select Training.
        if (s.route != 0 && s.route != 1 && s.route != 4) return false;
        if (s.previous != Menu && !LocalMode(s.previous)) return false;
        if (s.team != (s.mode == Sparring || s.mode == TeamTutorial)) return false;
        return true;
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
