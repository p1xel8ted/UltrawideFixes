#pragma once
#include "Movement.h"
#include "Objects.h"
#include "Options.h"

// The game ships Unreal's console but never makes one for its window.
namespace Console
{
    using namespace LionUI;

    // What GameplayStatics.SpawnObject takes and returns.
    struct SpawnValues { BYTE* type; BYTE* outer; BYTE* result; };

    static int owner, refused;
    static BYTE* made;

    static bool Allowed(BYTE* instance)
    {
        if (!Is(instance, "LionGameInstanceBP_C")) return false;
        auto platform = Ref(instance, 0x3D8);
        if (!Is(platform, "LionOnlinePlatformSubsystem")) return false;
        const int disconnected = Read<BYTE>(platform, 0x2FC), online = Read<BYTE>(platform, 0x2FA);
        auto game = Ref(instance, 0x220);
        if (!Is(game, "LionGame") || !Live(Ref(Ref(game, 0xD8), 0x28)))
            return Lion::ConsoleAllowed(disconnected, online, false, 0, 0, 0, 0);
        return Lion::ConsoleAllowed(disconnected, online, true, Read<BYTE>(game, 0x98),
            Read<BYTE>(game, 0x9A), Read<BYTE>(game, 0x9B), Read<BYTE>(game, 0x9C));
    }

    static BYTE* ConsoleClass(BYTE* viewport)
    {
        auto engine = Ref(viewport, 0x20);
        if (!Live(engine) || Ref(engine, 0xA80) != viewport) return nullptr;
        auto type = Ref(engine, 0x118);
        for (auto parent = type; parent; parent = Ref(parent, 0x40))
        {
            if (Named(parent, "Console")) return type;
        }
        return nullptr;
    }

    static bool CanSpawn()
    {
        auto spawn = Objects::spawn;
        return Objects::statics && spawn && Ref(spawn, 0x20) == Ref(Objects::statics, 0x10) &&
            (Read<DWORD>(spawn, 0xB8) & 0x2400) == 0x2400 && Read<BYTE>(spawn, 0xBC) == 3 &&
            Read<WORD>(spawn, 0xBE) == sizeof(SpawnValues) && Read<WORD>(spawn, 0xC0) == offsetof(SpawnValues, result) &&
            Ref(Ref(Objects::statics, 0), 0x268) == g_base + 0x13C0A50;
    }

    static void LogKey()
    {
        auto keys = Ref(Objects::input, 0x130);
        const char* text = "";
        const int length = keys && Read<int>(Objects::input, 0x138) > 0 ? NameText(Read<DWORD>(keys, 0), text) : 0;
        if (length) Log("Unreal console ready. Its key is %.*s.", length, text);
        else Log("Unreal console ready, but the game has no key set for it.");
    }

    static void Update(BYTE* player)
    {
        auto viewport = Ref(player, 0x78);
        if (!Is(viewport, "LionGameViewportClient")) return;
        const int index = Read<int>(viewport, 0xC);
        auto& slot = *reinterpret_cast<BYTE**>(viewport + 0x40);
        const bool allowed = Options::console && Allowed(Ref(viewport, 0x80));
        if (made && owner == index && slot == made)
        {
            if (allowed) return;
            // The engine clears it away once nothing points to it.
            slot = made = nullptr;
            Log("Unreal console removed: %s.", Options::console ? "not in local play" : "switched off");
            return;
        }
        if (!allowed || slot || refused == index || !Objects::Finished()) return;

        auto type = ConsoleClass(viewport);
        if (!type || !CanSpawn())
        {
            refused = index;
            Log("Unreal console left out: %s.", type ? "the game's object maker did not match" : "the engine has no console class");
            return;
        }
        SpawnValues values{ type, viewport, nullptr };
        reinterpret_cast<ProcessEvent>(g_base + 0x13C0A50)(Objects::statics, Objects::spawn, &values);
        if (slot || !Live(values.result) || Ref(values.result, 0x10) != type || Ref(values.result, 0x20) != viewport)
        {
            refused = index;
            Log("Unreal console left out: the game did not make one.");
            return;
        }
        slot = made = values.result;
        owner = index;
        LogKey();
    }
}
