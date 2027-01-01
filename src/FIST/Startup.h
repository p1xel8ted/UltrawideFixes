#pragma once

namespace Startup
{
    static Target setup = { "Unreal startup movie setup",
        "48 8B C4 55 41 54 48 8D 68 ? 48 81 EC ? ? ? ? 48 83 B9 A0 00 00 00 00 4C 8B E1 0F 85 ? ? ? ? 83 B9 B8 00 00 00 00 0F 8F ? ? ? ?" };
    static Target config = { "MoviePlayer startup list",
        "4C 8D 05 ? ? ? ? 48 8D 15 ? ? ? ? 4C 89 7D ? 0F 94 45 ? 4C 89 7D ? 48 89 5C 24 20 E8 ? ? ? ? 44 39 7D ?" };

    static bool Matches()
    {
        constexpr wchar_t key[] = L"StartupMovies";
        constexpr wchar_t section[] = L"/Script/MoviePlayer.MoviePlayerSettings";
        BYTE* name = AddressIn(config, 3, sizeof(key));
        BYTE* group = AddressIn(config, 10, sizeof(section));
        return Found(setup) && config.at == setup.at + 0xcf && name && group &&
            !memcmp(name, key, sizeof(key)) && !memcmp(group, section, sizeof(section));
    }

    // This void routine queues logos only. Returning with no list uses
    // the engine's normal no-movie path. Story playback uses Mana instead.
    static void (*original)(void*);
    static void Skip(void*)
    {
        Log("Skipped startup movie setup. Loading continues without logos.");
    }

    static void Install()
    {
        InstallFeature("Skip startup logos", { Require("MoviePlayer startup settings", Matches()),
            Detour(setup, &Skip, &original) });
    }
}
