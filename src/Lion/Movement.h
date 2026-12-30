#pragma once
#include "Projection.h"

namespace Lion
{
    // Lion measures distance in signed 32.32 world units, independently of
    // the resolution. Keep the original edge clearance on each side.
    constexpr int64_t Unit = int64_t(1) << 32;

    inline int64_t MovementLimit(int64_t stock, int64_t farWidth, int64_t arena,
                                 int width, int height)
    {
        if (height < 180 || width < 320 || width > 32768 || height > 32768 ||
            width * 9 <= height * 16 || stock <= 0 || arena <= stock ||
            arena > 100000 * Unit || farWidth < stock || farWidth > arena * 2)
            return stock;

        // Split the product so even the largest accepted frame fits in int64.
        const int64_t extra = width * 9 - height * 16;
        const int64_t base = height * 16;
        const int64_t increase = (farWidth / base) * extra + (farWidth % base) * extra / base;
        return increase >= arena - stock ? arena : stock + increase;
    }

    struct MovementBounds
    {
        int64_t stock{}, applied{};

        // The game can request its own spacing during a tag. Keep that value
        // and never use the previous override as the next resize's baseline.
        MovementBounds next(int64_t current, int64_t farWidth, int64_t arena,
                            int width, int height) const
        {
            const auto original = applied && current == applied ? stock : current;
            return { original, MovementLimit(original, farWidth, arena, width, height) };
        }
    };
}
