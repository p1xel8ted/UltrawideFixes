#pragma once
namespace Lens
{
    static Target endView = { "final post-processing",
        "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 30 48 8B D9 0F 29 74 24 20 48 81 C1 F0 15 00 00 E8 ? ? ? ? F3 0F 10 05 ? ? ? ? 33 F6" };
    static Target player = { "local post-processing call",
        "48 8D 54 24 ? 48 8B CB E8 ? ? ? ? 45 8B F5 44 39 AF 88 00 00 00 7E ? 49 8B F5" };
    static void (*finish)(BYTE*, void*);
    // Check both quality resets and the address passed to the engine's view override.
    static bool Layout()
    {
        return Found(endView) && ReadableImageRange(endView.at - g_base, 0x18c) &&
            !memcmp(endView.at + 0x85, "\x89\xb3\x04\x10\0\0", 6) &&
            !memcmp(endView.at + 0xd3, "\x89\xb3\xf0\x11\0\0", 6) &&
            !memcmp(endView.at + 0x185, "\x48\x8d\x93\xf0\x0d\0\0", 7);
    }

    static void Apply(BYTE* view)
    {
        if (!view || uintptr_t(view) % alignof(float)) return;
        float& fringe = *reinterpret_cast<float*>(view + 0x1004);
        float& vignette = *reinterpret_cast<float*>(view + 0x11f0);
        if (!std::isfinite(fringe) || !std::isfinite(vignette)) return;
        const int state = int(Controls::removeFringe) | (Controls::removeVignette << 1) |
            ((fringe > 0) << 2) | ((vignette > 0) << 3);
        static thread_local int last = -1;
        static thread_local float previousFringe, previousVignette;
        if (state != last || fabsf(previousFringe - fringe) >= .25f || fabsf(previousVignette - vignette) >= .25f)
        {
            Log("Player view: fringe %.3f to %.3f, vignette %.3f to %.3f.",
                fringe, Controls::removeFringe ? 0.f : fringe, vignette, Controls::removeVignette ? 0.f : vignette);
            last = state;
            previousFringe = fringe;
            previousVignette = vignette;
        }
        if (Controls::removeFringe) fringe = 0;
        if (Controls::removeVignette) vignette = 0;
    }

    static void Finish(BYTE* view, void* context)
    {
        finish(view, context);
        if (_ReturnAddress() != player.at + 13) return;
        Controls::Read();
        Apply(view);
    }
    static void Install()
    {
        InstallFeature("Player lens", { Require("local view", CallsTarget(player, 9, endView)),
            Require("final player view fields", Layout()),
            Detour(endView, &Finish, &finish) });
    }
}
