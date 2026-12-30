#pragma once
#include <cmath>
#include <cstring>

namespace WalkArea
{
    inline bool Offline(int mode, bool network)
    {
        if (network) return false;
        switch (mode)
        {
        case 2: case 3: case 4: // Arcade
        case 5: case 6: case 7: // Versus, Training, surprise match
        case 24: case 25: // Survival and back-to-back Versus
            return true;
        default:
            return false;
        }
    }

    inline int Percent(const char* enabled, const char* value)
    {
        if (strcmp(enabled, "1") != 0) return 0;
        int percent = 0;
        for (; *value; value++)
        {
            if (*value < '0' || *value > '9') return 0;
            percent = percent * 10 + *value - '0';
            if (percent > 100) return 0;
        }
        return percent;
    }

    struct Bounds
    {
        int left, right;

        bool valid() const
        {
            return left >= -100000 && right <= 100000 && left < right;
        }

        int width() const { return right - left; }
    };

    inline int Extra(Bounds edges, Bounds stage, float wider, int percent)
    {
        if (!edges.valid() || !stage.valid() || edges.width() >= stage.width() ||
            !std::isfinite(wider) || wider <= 1 || percent <= 0 || percent > 100) return 0;

        // Leave room for the camera to pan. Cutting this to the stage width
        // stops one fighter short of the wall when the camera is off centre.
        double extra = edges.width() * (wider - 1.0) * percent / 200;
        return extra > 100000 ? 0 : (int)(extra + 0.0001);
    }

    inline int ShotRoom(int room, int visible, int stage)
    {
        int limit = (stage - visible + 1) / 2;
        return room < limit ? room : limit;
    }

    // Adjust only the two values read by this call. Preserve any newer game writes.
    struct Expanded
    {
        int* left;
        int* right;
        Bounds saved;
        int room;

        Expanded(int* l, int* r, int increase) : left(l), right(r), saved{ *l, *r }, room(increase)
        {
            *left -= room;
            *right += room;
        }

        ~Expanded()
        {
            if (*left == saved.left - room) *left = saved.left;
            if (*right == saved.right + room) *right = saved.right;
        }
    };

    // The SpecialShot script removes a travelling shot on tick 65. Only the
    // expiry moves. Hits, clashes and the speed of the shot remain game-controlled.
    inline int Expiry(int age, int timer, int speed, int vertical, int room)
    {
        if (timer != 65 || age != timer - 1 || vertical != 0 || room <= 0 || room > 100000) return timer;
        if (speed != 24000 && speed != -24000 && speed != 32000 && speed != -32000) return timer;
        int step = speed < 0 ? -speed : speed;
        return timer + (room * 2000 + step - 1) / step;
    }
}
