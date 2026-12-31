#pragma once
#include <atomic>

// Release builds of Unreal leave the console out of the game's window but still ship it.
namespace Console
{
    static const DWORD PlayerViewport = 0x70;
    static const DWORD ViewportConsole = 0x40;
    static const DWORD EngineConsoleClass = 0xF0;
    static const DWORD EngineViewport = 0x780;
    static const DWORD ConsoleKeys = 0x130;

    static std::atomic<bool> wanted{ true };
    static bool installed;

    static void ReadSetting()
    {
        bool on = GetPrivateProfileIntA("General", "EnableConsole", 1, g_iniPath) != 0;
        static bool first = true;
        if (!first && on == wanted) return;

        first = false;
        wanted = on;
        Log("EnableConsole: %d. Offline fights only.", on);
    }

    static bool IsNamed(BYTE* type, const char* wantedName)
    {
        for (; Alive(type); type = *(BYTE**)(type + ClassParent))
        {
            char name[64];
            NameOf(type, name, sizeof(name));
            if (strcmp(name, wantedName) == 0) return true;
        }
        return false;
    }

    static void LogKey()
    {
        char key[64] = "unknown";
        for (int i = 0, count = *(int*)(ObjectTable + ObjectCount); i < count; i++)
        {
            BYTE* block = (*(BYTE***)ObjectTable)[i >> 16];
            BYTE* object = block != nullptr ? *(BYTE**)(block + (i & 0xFFFF) * ObjectEntrySize) : nullptr;
            if (!Alive(object)) continue;

            char name[64];
            NameOf(object, name, sizeof(name));
            if (strcmp(name, "Default__InputSettings") != 0) continue;

            BYTE* keys = *(BYTE**)(object + ConsoleKeys);
            if (keys != nullptr && *(int*)(object + ConsoleKeys + 8) > 0) NameOf(keys - ObjectName, key, sizeof(key));
            break;
        }
        Log("Unreal console ready. Its key is %s.", key);
    }

    static BYTE *viewport, *console, *failed;

    static void Update(BYTE* player, bool allowed)
    {
        BYTE* current = *(BYTE**)(player + PlayerViewport);
        if (!Alive(current)) return;

        BYTE*& slot = *(BYTE**)(current + ViewportConsole);
        if (current == viewport && slot != nullptr && slot == console)
        {
            if (allowed) return;

            // The engine clears it away once nothing points to it.
            slot = nullptr;
            viewport = console = nullptr;
            Log("Unreal console removed: %s", wanted ? "not in an offline fight" : "switched off");
            return;
        }
        if (!allowed || slot != nullptr || current == failed) return;

        failed = current;
        BYTE* engine = *(BYTE**)(current + ObjectOwner);
        BYTE* type = Alive(engine) && *(BYTE**)(engine + EngineViewport) == current ? *(BYTE**)(engine + EngineConsoleClass) : nullptr;
        if (!IsNamed(type, "Console") || !FirstFieldIs(current, "GameViewportClient", "ViewportConsole", ViewportConsole))
        {
            Log("Unreal console left out: the engine's window or console class isn't laid out as expected");
            return;
        }

        BYTE* made = ((BYTE* (*)(BYTE*, BYTE*))MakeObject.at)(type, current);
        if (!Alive(made) || *(BYTE**)(made + ObjectClass) != type || *(BYTE**)(made + ObjectOwner) != current || slot != nullptr)
        {
            Log("Unreal console left out: the engine didn't make one");
            return;
        }
        failed = nullptr;
        viewport = current;
        console = slot = made;
        LogKey();
    }

    // Runs before each picture, on the thread that plays the game.
    static void Follow(void* player)
    {
        BYTE* world = installed ? *(BYTE**)World : nullptr;
        if (world != nullptr && player != nullptr) Update((BYTE*)player, wanted && LocalFight(world));
    }

    static void Install(bool modeKnown)
    {
        installed = InstallFeature("Unreal console in offline fights", { Require(ViewPoint), Require("offline fights told apart", modeKnown),
            Require("object table", ObjectTable != nullptr), Require(MakeObject), Require(AppendName), Require(FreeMemory) });
    }
}
