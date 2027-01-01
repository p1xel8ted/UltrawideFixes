#pragma once
#include <atomic>

namespace PostProcessing
{
    static std::atomic<bool> removeVignette{ true };

    static void ReadSettings()
    {
        bool vignette = GetPrivateProfileIntA("Post-Processing", "DisableVignette", 1, g_iniPath) != 0;
        static bool first = true;
        if (!first && vignette == removeVignette) return;

        first = false;
        removeVignette = vignette;
        Log("DisableVignette: %d", vignette);
    }

    static constexpr DWORD EffectOfPart = 0x460;

    // Intros, close-ups and win poses darken the corners with a particle effect named for the Japanese
    // word for vignette. The game never uses the engine's own one. Particles are copied on several threads.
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
}
