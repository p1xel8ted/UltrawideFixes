#pragma once
#include <atomic>
#include <intrin.h>

// Takes the coloured outlines out of the picture. The game itself clears the
// engine's dark corners every frame, so those need no setting.
namespace PostProcessing
{
    static Target FinishView = { "final picture settings", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 30 48 8B D9 0F 29 74 24 20 48 81 C1 ? ? ? ? "
        "E8 ? ? ? ? F3 0F 10 05 ? ? ? ? 33 F6 48 8B C8 0F 2F 40 20" };
    static Target PlayerCall = { "player picture settings", "48 8D 54 24 50 48 8B CB E8 ? ? ? ? 45 8B F5 44 39 6F 68 7E ?" };
    static constexpr int CallOperand = 9;

    // Where the finished settings start in the view, and the two effects inside them.
    static constexpr int Settings = 0xE20, Fringe = Settings + 0x210, Corners = Settings + 0x3F8;

    static const BYTE* afterPlayerCall;
    static std::atomic<bool> removeFringe{true};

    static bool Layout()
    {
        if (!Found(FinishView) || !ReadableImageRange(FinishView.at - g_base, 0x172)) return false;
        const BYTE* code = FinishView.at;
        auto stores = [code](int at, const char* start, int start_size, int offset)
        {
            return !memcmp(code + at, start, start_size) && *(const int*)(code + at + start_size) == offset;
        };
        return stores(0x85, "\x89\xB3", 2, Fringe) && stores(0x12C, "\x89\xB3", 2, Corners) &&
            stores(0x16B, "\x48\x8D\x93", 3, Settings);
    }

    static void ReadSettings()
    {
        bool remove = GetPrivateProfileIntA("Post-Processing", "DisableChromaticAberration", 1, g_iniPath) != 0;
        static bool first = true;
        if (removeFringe.exchange(remove) == remove && !first) return;
        first = false;
        Log("DisableChromaticAberration=%d: coloured outlines %s", remove, remove ? "removed" : "left to the game");
    }

    static void Apply(BYTE* view)
    {
        float& fringe = *(float*)(view + Fringe);
        bool remove = removeFringe;
        static float last = -1.0f;
        static int lastRemove = -1;
        if (fringe != last || lastRemove != (int)remove)
        {
            static int lines;
            if (lines < 40 || lastRemove != (int)remove)
            {
                ++lines;
                Log("Player view: coloured outlines %.3f, %s", fringe, remove ? "drawn at 0" : "left alone");
            }
            last = fringe;
            lastRemove = remove;
        }
        if (remove) fringe = 0.0f;
    }

    static void (*finish)(BYTE*, void*);
    static void FinishHook(BYTE* view, void* context)
    {
        finish(view, context);
        // Mirrors and other pictures inside the scene go through here too.
        if (_ReturnAddress() == afterPlayerCall) Apply(view);
    }

    static void Install()
    {
        bool player = CallsTarget(PlayerCall, CallOperand, FinishView);
        if (player) afterPlayerCall = PlayerCall.at + CallOperand + 4;
        InstallFeature("Coloured outline removal", { Require("player view", player), Require("picture settings", Layout()),
            Detour(FinishView, &FinishHook, &finish) });
    }
}
