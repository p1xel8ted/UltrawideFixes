#pragma once
#include "Projection.h"

namespace Lion
{
    // Lion measures distance in signed 32.32 world units, independently of
    // the resolution. Keep the original edge clearance on each side.
    constexpr int64_t Unit = int64_t(1) << 32;

    // OfflineLauncher keeps the instance at 0 during disconnected play.
    // Require the platform's explicit disconnected flag and a local match.
    constexpr bool LocalFight(int disconnected, int online, int session, int state, int local, int training,
                              int replay, int spectating, int validation)
    {
        return disconnected == 1 && online == 0 && (session == 0 || session == 1) &&
            state == 3 && local == 1 && (training == 0 || training == 1) &&
            replay == 0 && spectating == 0 && validation == 0;
    }

    // Menus and local fights, whatever stage the fight is at.
    constexpr bool ConsoleAllowed(int disconnected, int online, bool fight, int local, int replay, int spectating,
                                  int validation)
    {
        return disconnected == 1 && online == 0 &&
            (!fight || (local == 1 && replay == 0 && spectating == 0 && validation == 0));
    }

    inline int64_t MovementLimit(int64_t stock, int64_t farWidth, int64_t arena,
                                 int width, int height, int percent = 100)
    {
        if (percent <= 0 || percent > 100 ||
            height < 180 || width < 320 || width > 32768 || height > 32768 ||
            width * 9 <= height * 16 || stock <= 0 || arena <= stock ||
            arena > 100000 * Unit || farWidth < stock || farWidth > arena * 2)
            return stock;

        // Split the product so even the largest accepted frame fits in int64.
        const int64_t extra = width * 9 - height * 16;
        const int64_t base = height * 16;
        const int64_t increase = (farWidth / base) * extra + (farWidth % base) * extra / base;
        // A percentage of the usable room still works on screens wider than the arena.
        const auto room = increase >= arena - stock ? arena - stock : increase;
        return stock + room * percent / 100;
    }

    struct MovementBounds
    {
        int64_t stock{}, applied{};

        // The game can request its own spacing during a tag. Keep that value
        // and never use the previous override as the next resize's baseline.
        MovementBounds next(int64_t current, int64_t farWidth, int64_t arena,
                            int width, int height, int percent = 100) const
        {
            const auto original = applied && current == applied ? stock : current;
            return { original, MovementLimit(original, farWidth, arena, width, height, percent) };
        }
    };
}
