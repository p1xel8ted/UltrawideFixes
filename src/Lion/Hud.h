#pragma once
#include "Projection.h"
#include "../Native/NativeDisplay.h"

namespace Lion
{
    // UE 5.4 FAnchors uses two double-precision vectors.
    struct Anchors
    {
        double left = 0, top = 0, right = 1, bottom = 1;
    };
    static_assert(sizeof(Anchors) == 0x20);

    inline bool Same(Anchors a, Anchors b)
    {
        return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
    }

    inline bool CanAdjust(Anchors current, Anchors last)
    {
        return Same(current, {}) || Same(current, last);
    }

    inline bool MeterAnchors(NativeDisplay::Rect client, Anchors& result)
    {
        const auto box = client.fit(Aspect);
        if (!box.valid()) return false;
        const double x = (box.x - client.x) / client.width;
        const double y = (box.y - client.y) / client.height;
        result = { x, y, 1 - x, 1 - y };
        return true;
    }
}
