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

    // How a backdrop drawn for 16:9 is made to cover the window.
    enum class Fill : uint8_t
    {
        Stretch, // plain colours and blur
        Cover,   // artwork, kept in proportion
        Across,  // a banner from side to side, no taller than it was
        Bottom,  // a gradient along the bottom edge, height units tall
        Middle,  // like Cover, for artwork placed in the centre
        Enlarge, // artwork whose scale the game animates
        Taller   // the Climb's route, lines and icons
    };

    inline Backdrop FillWindow(Scale window, Fill fill, double height = 0)
    {
        if (Same(window, {})) return {};
        if (fill == Fill::Cover || fill == Fill::Middle) window.x = window.y = window.x > window.y ? window.x : window.y;
        if (fill == Fill::Across) window.y = 1;
        // It grows from its own centre, so it needs twice the missing distance.
        if (fill == Fill::Bottom) window.y = height > 0 ? 1 + 1080 * (window.y - 1) / height : 1;
        return { window, 2 }; // EWidgetClipping::ClipToBoundsWithoutIntersecting
    }

    struct Picture
    {
        float width = 1920, height = 1080;
    };

    struct Enlarged
    {
        Padding margin{};
        Picture picture;
        uint8_t clip = 0;
    };

    inline bool Same(Enlarged a, Enlarged b)
    {
        return Same(a.margin, b.margin) && a.picture.width == b.picture.width &&
            a.picture.height == b.picture.height && a.clip == b.clip;
    }

    // As big as Cover, from negative margins. The picture grows by what they take
    // away, so the menu still measures 1920x1080 and nothing on it moves.
    inline Enlarged Enlarge(Scale window)
    {
        const auto cover = FillWindow(window, Fill::Cover);
        if (!cover.clip) return {};
        const float x = float(960 * (cover.scale.x - 1)), y = float(540 * (cover.scale.y - 1));
        return { { -x, -y, -x, -y }, { 1920 + 2 * x, 1080 + 2 * y }, cover.clip };
    }

    // The Climb's route keeps its width and the 600 the game leaves on its right.
    inline Enlarged Taller(Scale window)
    {
        if (window.y == 1) return { { 0, 0, 600, 0 } };
        const float y = float(540 * (window.y - 1));
        return { { 0, -y, 600, -y }, {}, 2 };
    }

    // The scrolling list inside the route.
    struct Scroll
    {
        Padding margin{};
        uint8_t clip = 0, top = 0, bottom = 0; // how the two scroll shadows are drawn, 0 for not at all
    };

    inline bool Same(Scroll a, Scroll b)
    {
        return Same(a.margin, b.margin) && a.clip == b.clip && a.top == b.top && a.bottom == b.bottom;
    }

    // It stays where the game had it, so it scrolls the same, but shows past its ends.
    inline Scroll KeepScroll(Scroll stock, float room)
    {
        return room > 0 ? Scroll{ { 0, room, 0, room } } : stock;
    }

    // Scale and clipping have separate setters. One can fail after the other
    // worked, so put both back.
    template<class Apply>
    Result SetBackdrop(Backdrop before, Backdrop desired, Apply apply)
    {
        if (apply(desired)) return Result::Applied;
        return apply(before) ? Result::Restored : Result::Incomplete;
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
