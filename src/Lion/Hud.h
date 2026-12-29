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

    // Both materials sample by image height. Keep the game's current animation
    // value and cancel only the extra height of the selection layout.
    struct ArtScale
    {
        float original{}, applied{};

        ArtScale fit(float value, int height, bool stage) const
        {
            if (!(value > 0 && value <= 16) || height < 1080 || height > 1920) return {};
            const float scale = value == applied ? original : value;
            // StagePreview has a one-unit inset along each horizontal edge.
            const int inset = stage ? 2 : 0;
            return { scale, scale * (float(1080 - inset) / (height - inset)) };
        }
    };

    struct Padding
    {
        float left, top, right, bottom;
    };
    static_assert(sizeof(Padding) == 16);

    inline Padding ControlPadding(int height)
    {
        const auto inset = (height - 1080) * 0.5f;
        return { 0, inset, 0, inset };
    }

    inline bool Same(Padding a, Padding b)
    {
        return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
    }

    struct Scale
    {
        double x = 1, y = 1;
    };
    static_assert(sizeof(Scale) == 16);

    inline bool Same(Scale a, Scale b)
    {
        return a.x == b.x && a.y == b.y;
    }

    inline bool BackdropScale(NativeDisplay::Rect client, Scale& result)
    {
        const auto area = client.fit(Aspect);
        if (!area.valid() || client.width < 320 || client.height < 180 ||
            client.aspect() < 1 || client.aspect() > 8) return false;
        result = { client.width / area.width, client.height / area.height };
        return true;
    }

    struct Backdrop
    {
        Scale scale;
        uint8_t clip = 0;
    };

    inline bool Same(Backdrop a, Backdrop b)
    {
        return a.clip == b.clip && Same(a.scale, b.scale);
    }

    enum class Result { Applied, Restored, Incomplete };

    // The two layers have separate setters. A setter can fail after changing
    // just the scale, so restore the rejected layer too.
    template<class Apply>
    Result SetBackdrops(Backdrop blur, Backdrop bg, Backdrop desired, Apply apply)
    {
        if (!apply(true, desired))
        {
            return apply(true, blur) ? Result::Restored : Result::Incomplete;
        }
        if (apply(false, desired)) return Result::Applied;
        const bool restored = apply(false, bg);
        return apply(true, blur) && restored ? Result::Restored : Result::Incomplete;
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
