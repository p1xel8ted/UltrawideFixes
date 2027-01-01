#pragma once

// Panels that aren't windows of their own are drawn from a few lists the game keeps and reuses. A list
// remembers how big its panel was when the list was made and leaves out slanted bars past that edge.
// The fix widens the fight HUD after its first list is made, which left the right-hand bars empty
// now and then.
namespace DrawingLists
{
    static Target DrawPanel = { "off-screen panel drawing", "48 8B C4 55 53 48 8D 68 D8 48 81 EC 18 01 00 00 48 89 70 E8 48 8B 75 58 48 89 78 E0 48 8B 7D 50 4C 89 60 D8 4D 8B E1" };
    static Target Reuse = { "drawing list for a panel", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 54 41 56 41 57 "
        "48 83 EC 30 33 F6 4C 8B FA 48 8B E9 39 71 28 7E" };
    static Target KeptSize = { "drawing list size", "48 8B 0A 48 85 C9 74 ? 48 8D 54 24 ? E8 ? ? ? ? F2 0F 10 00 F2 0F 11 83 ? ? ? ? 48 8B C3" };
    static constexpr int ReuseCall = 0x15D;

    static DWORD listSize;

    // Where the size is kept comes from the code that first fills it in.
    static bool Resolve()
    {
        if (!Found(DrawPanel) || !Found(Reuse) || !Found(KeptSize)) return false;

        const BYTE* call = DrawPanel.at + ReuseCall;
        if (!ReadableImageRange(call - g_base, 5) || *call != 0xE8) return false;

        int distance;
        memcpy(&distance, call + 1, sizeof(distance));
        memcpy(&listSize, KeptSize.at + 26, sizeof(listSize));
        return call + 5 + distance == Reuse.at && listSize < 0x1000;
    }

    // Left, top, right and bottom of the panel being drawn on this thread. Real windows never set it.
    static thread_local const float* drawn;

    static BYTE* (*reuse)(void*, void*);
    static BYTE* ReuseHook(void* lists, void* window)
    {
        const float* area = drawn;
        BYTE* list = reuse(lists, window);
        if (area == nullptr) return list;

        float* kept = (float*)(list + listSize);
        if (!(area[2] > kept[0] || area[3] > kept[1])) return list;

        // Only ever made bigger, so nothing the game would have drawn is left out.
        float wide = max(area[2], kept[0]), tall = max(area[3], kept[1]);
        Log("A drawing list still set to %.0fx%.0f was brought up to %.0fx%.0f to cover its panel", kept[0], kept[1], wide, tall);
        kept[0] = wide;
        kept[1] = tall;
        return list;
    }

    static void (*drawPanel)(void*, void*, void*, void*, void*, const float*, float, bool);
    static void DrawPanelHook(void* renderer, void* hits, void* target, void* window, void* place, const float* area, float time, bool later)
    {
        const float* before = drawn;
        drawn = area;
        drawPanel(renderer, hits, target, window, place, area, time, later);
        drawn = before;
    }

    static void Install()
    {
        InstallFeature("Bars kept on widened panels", { Require("off-screen panel drawing uses the lists", Resolve()),
            Detour(Reuse, &ReuseHook, &reuse), Detour(DrawPanel, &DrawPanelHook, &drawPanel) });
    }
}
