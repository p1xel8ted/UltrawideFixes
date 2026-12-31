#pragma once
#include <atomic>
#include <intrin.h>

namespace PostProcessing
{
    static Target FinishView = { "final post-processing", "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 83 EC 30 48 8B D9 0F 29 74 24 ? "
        "48 81 C1 ? ? ? ? E8 ? ? ? ? F3 0F 10 05 ? ? ? ? 33 F6 48 8B C8 0F 2F 40 20" };
    static Target PlayerCall = { "player post-processing call", "48 8D 54 24 ? 48 8B CB E8 ? ? ? ? 45 8B F5 44 39 AF 90 00 00 00 7E ? 49 8B F5" };
    static constexpr int CallOperand = 9;
    static const BYTE* afterPlayerCall;

    // Every picture gets a fresh blend of the stage's and the camera's effects, kept in the view.
    static constexpr int Blend = 0xEB0;
    static constexpr int Fringe = Blend + 0x214;
    static constexpr int Vignette = Blend + 0x408;

    static std::atomic<bool> removeFringe{ true }, removeVignette{ true };

    // The game itself clears both values here at low quality, so its own code shows where they are.
    static bool Layout(const Target& target)
    {
        if (!Found(target) || !ReadableImageRange(target.at - g_base, 0x1B1)) return false;

        auto uses = [&](int at, const char* code, int size, int place)
        {
            return !memcmp(target.at + at, code, size) && !memcmp(target.at + at + size, &place, sizeof(place));
        };
        return uses(0x85, "\x89\xB3", 2, Fringe) && uses(0xCE, "\x89\xB3", 2, Vignette) && uses(0x1AA, "\x48\x8D\x93", 3, Blend);
    }

    static void ReadSettings()
    {
        bool fringe = GetPrivateProfileIntA("Post-Processing", "DisableChromaticAberration", 1, g_iniPath) != 0;
        bool vignette = GetPrivateProfileIntA("Post-Processing", "DisableVignette", 1, g_iniPath) != 0;
        static bool first = true;
        if (!first && fringe == removeFringe && vignette == removeVignette) return;

        first = false;
        removeFringe = fringe;
        removeVignette = vignette;
        Log("DisableChromaticAberration: %d, DisableVignette: %d", fringe, vignette);
    }

    static void Apply(BYTE* view)
    {
        float& fringe = *(float*)(view + Fringe);
        float& vignette = *(float*)(view + Vignette);
        bool noFringe = removeFringe, noVignette = removeVignette;

        // Stages and supers move these all the time, so only new states and the first use of each are logged.
        static int logged = -1;
        int now = (noFringe ? 1 : 0) + (noVignette ? 2 : 0) + (fringe > 0 ? 4 : 0) + (vignette > 0 ? 8 : 0);
        if (logged != now)
        {
            logged = now;
            Log("Player view: chromatic aberration %.3f to %.3f, vignette %.3f to %.3f", fringe, noFringe ? 0 : fringe,
                vignette, noVignette ? 0 : vignette);
        }
        if (noFringe) fringe = 0;
        if (noVignette) vignette = 0;
    }

    static constexpr DWORD EffectOfPart = 0x460;

    // Close-ups and win poses darken the corners with a particle effect named for the Japanese word
    // for vignette, not with the engine's own setting. Its particles are copied on several threads.
    static bool DarkensCorners(BYTE* part)
    {
        if (!removeVignette || ObjectTable == nullptr) return false;

        static const bool known = [](BYTE* first)
        {
            bool fits = FirstFieldIs(first, "ParticleSystemComponent", "Template", EffectOfPart);
            if (!fits) Log("Dark corners in close-ups stay: the engine's particle class isn't laid out as expected");
            return fits;
        }(part);
        BYTE* effect = known ? *(BYTE**)(part + EffectOfPart) : nullptr;
        if (effect == nullptr) return false;

        struct Seen { unsigned long long key; bool dark; };
        static thread_local Seen seen[256];
        unsigned long long key = *(unsigned long long*)(effect + ObjectName);
        Seen& last = seen[key / 2 % 256];
        if (last.key != key)
        {
            char name[64];
            NameOf(effect, name, sizeof(name));
            last = { key, strstr(name, "Binet") != nullptr };
            static std::atomic<bool> logged;
            if (last.dark && !logged.exchange(true)) Log("Dark corners in close-ups removed: the game draws them with %s", name);
        }
        return last.dark;
    }

    static void (*finishView)(BYTE*, void*);
    static void FinishViewHook(BYTE* view, void* context)
    {
        finishView(view, context);

        // Portraits and other pictures inside the picture come through here from elsewhere.
        if (_ReturnAddress() == afterPlayerCall) Apply(view);
    }

    static void Install()
    {
        bool player = CallsTarget(PlayerCall, CallOperand, FinishView);
        if (player) afterPlayerCall = PlayerCall.at + CallOperand + 4;
        InstallFeature("Chromatic aberration and vignette off", { Require("player view call", player),
            Require("places in the view", Layout(FinishView)), Detour(FinishView, &FinishViewHook, &finishView) });
    }
}
