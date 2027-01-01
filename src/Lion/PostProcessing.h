#pragma once
#include "Options.h"
#include "Pacing.h"

// Colour fringes and dark corners. Both are switched where the engine reads
// them, before it finishes the settings for each picture.
namespace PostProcessing
{
    using namespace LionUI;

    constexpr DWORD ShowFlags = 0xB8; // in the game's viewport
    constexpr DWORD VignetteFlag = 0x100;

    static Pacing::Borrowed<float> fringe;
    static int cleared; // the viewport whose dark corners were turned off

    static float* FringeLimit()
    {
        static float* value;
        static bool looked;
        if (looked) return value;
        auto console = Ref(g_base, Pacing::ConsoleRva);
        if (!console) return nullptr;
        looked = true;
        using Find = BYTE* (*)(BYTE*, const wchar_t*, bool);
        auto variable = reinterpret_cast<Find>(Ref(Ref(console, 0), 0xB8))(console, L"r.SceneColorFringe.Max", false);
        using Data = float* (*)(BYTE*);
        auto data = variable ? reinterpret_cast<Data>(Ref(Ref(variable, 0), 0x68))(variable) : nullptr;
        if (data && *data >= -1 && *data <= 100) value = data;
        if (!value) Log("Chromatic aberration left alone: the engine's limit was not found.");
        return value;
    }

    static void Fringe()
    {
        auto limit = FringeLimit();
        if (!limit) return;
        const float before = *limit;
        // Zero removes the effect. The game's -1 means no limit.
        if (Options::noFringe) fringe.Set(limit, 0);
        else fringe.Restore();
        if (*limit != before) Log("Chromatic aberration limit %.2f to %.2f.", before, *limit);
    }

    static void Vignette(BYTE* player)
    {
        auto viewport = Ref(player, 0x78);
        if (!Is(viewport, "LionGameViewportClient")) return;
        const int index = Read<int>(viewport, 0xC);
        auto& flags = *reinterpret_cast<DWORD*>(viewport + ShowFlags);
        if (Options::noVignette && (flags & VignetteFlag))
        {
            const DWORD before = flags;
            flags &= ~VignetteFlag;
            if (cleared != index) Log("Vignette turned off, view flags %08lX to %08lX.", before, flags);
            cleared = index;
        }
        else if (!Options::noVignette && cleared)
        {
            if (cleared == index) flags |= VignetteFlag;
            cleared = 0;
            Log("Vignette given back to the game, view flags %08lX.", flags);
        }
    }

    static void Update(BYTE* player)
    {
        Fringe();
        Vignette(player);
    }
}
