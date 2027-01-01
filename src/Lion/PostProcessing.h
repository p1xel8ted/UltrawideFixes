#pragma once
#include "MeterLayout.h"
#include "Options.h"

// Dark corners, switched where the engine reads them before each picture.
namespace PostProcessing
{
    using namespace LionUI;

    constexpr DWORD ShowFlags = 0xB8; // in the game's viewport
    constexpr DWORD VignetteFlag = 0x100;

    static int cleared; // the viewport whose dark corners were turned off

    static void Update(BYTE* player)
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
}
