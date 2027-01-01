#pragma once
#include "MeterLayout.h"

// A few objects that nothing the fix already follows points to. The game has
// about 300,000, so look through a small part each frame.
namespace Objects
{
    using namespace LionUI;

    constexpr DWORD TableRva = 0xB057E20;
    constexpr int PerFrame = 4096, Passes = 5;

    static BYTE *instance, *layouts, *statics, *spawn, *input;
    static int next, passes;

    static bool Complete() { return layouts && statics && spawn && input; }
    static bool Finished() { return Complete() || passes >= Passes; }

    static void Keep(BYTE* object)
    {
        if (Named(object, "LionPrimaryLayoutSubsystem"))
        {
            if (Is(object, "LionPrimaryLayoutSubsystem") && Ref(object, 0x20) == instance) layouts = object;
        }
        else if (Named(object, "Default__GameplayStatics")) statics = object;
        else if (Named(object, "Default__InputSettings")) input = object;
        else if (Named(object, "SpawnObject") && Named(Ref(object, 0x20), "GameplayStatics")) spawn = object;
    }

    static void Look(BYTE* player)
    {
        auto current = Ref(Ref(player, 0x78), 0x80);
        if (!current) return;
        if (current != instance)
        {
            instance = current;
            layouts = nullptr;
            next = passes = 0;
        }
        if (Finished()) return;
        auto chunks = Ref(g_base, TableRva);
        const int count = Read<int>(g_base, TableRva + 0x14);
        if (!chunks || count <= 0) return;
        const int end = next + PerFrame < count ? next + PerFrame : count;
        for (; next < end; ++next)
        {
            auto chunk = Ref(chunks, size_t(next >> 16) * 8);
            auto object = Ref(chunk, size_t(next & 0xFFFF) * 0x18);
            if (object) Keep(object);
        }
        if (next < count && !Complete()) return;
        next = 0;
        ++passes;
        if (Finished())
        {
            Log("Looked through %d game objects %d times: screen layout %s, object maker %s, input settings %s.", count, passes,
                layouts ? "found" : "missing", statics && spawn ? "found" : "missing", input ? "found" : "missing");
        }
    }

    // The game's own holder of every full-screen menu.
    static BYTE* PrimaryLayout()
    {
        if (!Is(layouts, "LionPrimaryLayoutSubsystem") || Ref(layouts, 0x20) != instance) return nullptr;
        return Ref(layouts, 0x40);
    }
}
