#pragma once
#include <cmath>
#include <initializer_list>
#include <cstddef>
#include <cstdint>

namespace Lion
{
    struct Rect
    {
        int32_t left, top, right, bottom;
        double width() const { return double(right) - left; }
        double height() const { return double(bottom) - top; }
    };

    // FSceneViewProjectionData, Lion UE 5.4.4. Materials can blend between
    // perspective and orthographic, so the two must agree in pixel space.
    struct Projection
    {
        uint8_t view[0xA0];
        double perspective[4][4];
        double ortho[4][4];
        uint8_t padding[0x10];
        Rect full;
        uint8_t extra[0x18];
        Rect constrained;
    };
    static_assert(offsetof(Projection, ortho) == 0x120);
    static_assert(offsetof(Projection, full) == 0x1B0);
    static_assert(offsetof(Projection, constrained) == 0x1D8);

    constexpr double Aspect = 16.0 / 9.0;

    inline bool StockScale(const double matrix[4][4])
    {
        const double x = matrix[0][0], y = matrix[1][1];
        return x > 0 && x < 1e6 && std::abs(y / x - Aspect) < 0.002;
    }

    inline bool Expand(Projection& data)
    {
        const auto& full = data.full;
        const auto& box = data.constrained;
        if (full.left || full.top || full.width() < 320 || full.height() < 180 ||
            full.width() > 32768 || full.height() > 32768 ||
            box.left < 0 || box.top < 0 || box.right > full.right || box.bottom > full.bottom ||
            box.width() <= 0 || box.height() <= 0 ||
            (box.width() == full.width() && box.height() == full.height())) return false;

        // Accept the engine's integer rounding of the centred 16:9 rectangle.
        if (std::abs(box.left - (full.width() - box.width()) / 2) > 1 ||
            std::abs(box.top - (full.height() - box.height()) / 2) > 1 ||
            std::abs(box.width() / Aspect - box.height()) > 2 ||
            (box.width() < full.width() - 1 && box.height() < full.height() - 1) ||
            !StockScale(data.perspective) || !StockScale(data.ortho)) return false;

        // Keep the stock framing on the short axis. Derive the other scale
        // from the exact aspect so a rounded viewport cannot distort a circle.
        const double ratio = full.width() / full.height();
        for (auto matrix : { data.perspective, data.ortho })
        {
            const int axis = ratio > Aspect ? 0 : 1;
            const double scale = axis == 0 ? matrix[1][1] / ratio / matrix[0][0]
                                           : matrix[0][0] * ratio / matrix[1][1];
            for (int row = 0; row < 4; ++row)
            {
                matrix[row][axis] *= scale;
            }
        }
        data.constrained = full;
        return true;
    }
}
