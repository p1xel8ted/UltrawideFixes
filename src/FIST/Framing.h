#pragma once
#include <cmath>

namespace Framing
{
    // Auto retains FIST's fitted 1920x1080 title canvas and edge-aligned HUD.
    constexpr int ratios[] = { 0, 16, 21, 32 };

    inline int Width(int width, int height, int choice, bool menu)
    {
        const int standard = (height * 16 + 4) / 9;
        const int original = menu && width > standard ? standard : width;
        if (choice < 1 || choice > 3 || height * ratios[choice] > width * 9) return original;
        return (height * ratios[choice] + 4) / 9;
    }

    inline int Next(int width, int height, int choice, bool menu)
    {
        int original = Width(width, height, 0, menu);
        if (Width(width, height, choice, menu) == original) choice = 0;
        for (int i = choice + 1; i <= 3; ++i)
        {
            if (Width(width, height, i, menu) != original) return i;
        }
        return 0;
    }

    struct View
    {
        unsigned char originAndRotation[0x50];
        float m[16];
        RECT full, fitted;
    };
    static_assert(offsetof(View, full) == 0x90 && offsetof(View, fitted) == 0xA0);

    inline bool Valid(const View& view)
    {
        const auto& r = view.fitted;
        const auto& screen = view.full;
        if (screen.left || screen.top || screen.right > 65536 || screen.bottom > 65536 ||
            r.left < 0 || r.top < 0 || r.right <= r.left || r.bottom <= r.top ||
            r.right > screen.right || r.bottom > screen.bottom) return false;
        auto m = view.m;
        if (m[11] != 1 || m[15] != 0 || !(m[0] > 0) || !(m[5] > 0)) return false;
        return fabsf(m[5] / m[0] * (r.bottom - r.top) - (r.right - r.left)) <= 2.f;
    }

    // Operate once on the fresh perspective matrix. Leave depth and lens
    // offsets intact. The game's single-axis crop uses a fixed horizontal FOV.
    inline void Fit(View& view, unsigned char axis, bool constrained, int percent)
    {
        const float ratio = float(view.full.right) / view.full.bottom;
        const float reference = 16.f / 9;
        float* m = view.m;
        float vertical = m[5];
        if (constrained)
        {
            // A narrower window needs more height, a wider one needs more width.
            if (ratio < m[5] / m[0]) vertical = m[0] * ratio;
            view.fitted = view.full;
        }
        else if (axis == 1 || (axis == 2 && ratio > 1.f))
        {
            if (ratio > reference) vertical = m[0] * reference;
        }
        if (percent != 100)
        {
            const float angle = atanf(1.f / vertical) * (percent / 100.f);
            vertical = 1.f / tanf(angle < 1.56207f ? angle : 1.56207f);
        }
        if (vertical == m[5] && !constrained) return;
        m[0] = vertical / ratio;
        m[5] = vertical;
    }
}
