#pragma once
#include "Projection.h"
#include "../Native/NativeDisplay.h"

namespace Lion
{
    // The two world widgets have a 1920-wide layout, but their render
    // targets use the window height to choose a 16:9 pixel resolution.
    inline int SelectionHeight(NativeDisplay::Rect client)
    {
        if (!client.valid() || client.width < 320 || client.height < 180) return 0;
        if (client.aspect() >= Aspect) return 1080;
        if (client.aspect() < 1.0) return 1080;
        return int(std::ceil(1920.0 * client.height / client.width));
    }

    inline int DrawHeight(int width, int layoutHeight)
    {
        return (width * layoutHeight + (layoutHeight == 1080 ? 960 : 1919)) / 1920;
    }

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
