#pragma once

namespace Console
{
    static Target event = { "Unreal ProcessEvent",
        "40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 48 8D 6C 24 30 48 89 9D 18 01 00 00" };
    static bool enabled;

    static void Install()
    {
        enabled = GetPrivateProfileIntW(L"General", L"EnableConsole", 1, Controls::ini) != 0;
        Log("EnableConsole=%d at startup.", enabled);
        if (!enabled) return;
        enabled = InstallFeature("Unreal console", {
            Require(event), Require("object table and names", Hud::Ready())
        });
    }

    // Called from the local player's projection on the game thread.
    static void Ensure()
    {
        if (!enabled) return;
        BYTE* instance = ObjectField(Hud::World(), 0x180);
        if (!Hud::Live(instance) || !Hud::Readable(instance, 0x48)) return;
        BYTE** players = *reinterpret_cast<BYTE***>(instance + 0x38);
        if (*reinterpret_cast<int*>(instance + 0x40) != 1 || !Hud::Readable(players, sizeof(void*))) return;
        BYTE* viewport = ObjectField(players[0], 0x70);
        if (!Hud::Is(viewport, "ZingangGameViewportClient") || ObjectField(viewport, 0x78) != Hud::World()) return;
        enabled = false;
        if (ObjectField(viewport, 0x40))
        {
            Log("The game already has a console.");
            return;
        }

        BYTE* engine = ObjectField(viewport, 0x20);
        BYTE* type = ObjectField(engine, 0xf0);
        BYTE* base = ObjectField(ObjectField(viewport, 0x10), 0x40);
        BYTE* property = ObjectField(base, 0x50);
        if (!Hud::Is(engine, "GameEngine") || ObjectField(engine, 0x780) != viewport ||
            !Hud::Is(type, "Class") || !Hud::Named(type, "Console") ||
            !Hud::Named(base, "GameViewportClient") || !Hud::Readable(property, 0x80) ||
            *reinterpret_cast<BYTE**>(property + 0x10) != base ||
            *reinterpret_cast<int*>(property + 0x3c) != sizeof(void*) ||
            *reinterpret_cast<int*>(property + 0x4c) != 0x40 ||
            *reinterpret_cast<BYTE**>(property + 0x78) != type)
        {
            Log("Console skipped because the viewport property or engine did not match.");
            return;
        }

        struct Spawn { BYTE *type, *outer, *result; } args{ type, viewport, nullptr };
        BYTE* spawn = nullptr;
        const int count = *Hud::count;
        for (int i = 0; i < count && count < 0x1000000; ++i)
        {
            BYTE* obj = Hud::Resolve(i);
            if (Hud::Named(obj, "SpawnObject") && Hud::Is(obj, "Function") &&
                Hud::Named(ObjectField(obj, 0x20), "GameplayStatics"))
            {
                spawn = obj;
                break;
            }
        }
        BYTE* owner = ObjectField(spawn, 0x20);
        BYTE* statics = ObjectField(owner, 0x118);
        // Default objects are deliberately excluded from Hud::Live.
        if (!Hud::Readable(spawn, 0xba) || !Hud::Readable(statics, 0x28) ||
            !Hud::Readable(*reinterpret_cast<BYTE**>(statics), 0x44 * sizeof(void*)) ||
            !(*reinterpret_cast<unsigned*>(statics + 8) & 0x10) ||
            *reinterpret_cast<BYTE**>(statics + 0x10) != owner ||
            (*reinterpret_cast<unsigned*>(spawn + 0xb0) & 0x2400) != 0x2400 ||
            spawn[0xb4] != 3 || *reinterpret_cast<WORD*>(spawn + 0xb6) != sizeof(args) ||
            *reinterpret_cast<WORD*>(spawn + 0xb8) != offsetof(Spawn, result) ||
            (*reinterpret_cast<BYTE***>(statics))[0x43] != event.at)
        {
            Log("Console skipped because GameplayStatics.SpawnObject did not match.");
            return;
        }

        reinterpret_cast<void(*)(BYTE*, BYTE*, Spawn*)>(event.at)(statics, spawn, &args);
        if (ObjectField(args.result, 0x10) != type || ObjectField(args.result, 0x20) != viewport ||
            ObjectField(engine, 0x780) != viewport || ObjectField(viewport, 0x78) != Hud::World() ||
            ObjectField(viewport, 0x40))
        {
            Log("Console creation or viewport validation failed.");
            return;
        }
        *reinterpret_cast<BYTE**>(viewport + 0x40) = args.result;
        Log("Attached Unreal console to the local viewport.");
    }
}
