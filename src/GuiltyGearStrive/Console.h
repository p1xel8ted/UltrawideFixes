#pragma once

// Gives the game's window the Unreal console that it ships without.
namespace Console
{
    static Target Create = { "create object", "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 50 48 8B FA 48 8B D9 48 85 C9 0F 84 ? ? ? ? E8 ? ? ? ? "
        "48 85 C0 0F 84 ? ? ? ? 48 8D 50 30 48 63 40 38 3B 43 38" };
    static Target ConsoleClass = { "console", ClassGetter, false, nullptr, 0, L"Console", 0x40 };
    static Target WindowClass = { "game viewport", ClassGetter, false, nullptr, 0, L"GameViewportClient", 0x40 };

    static constexpr DWORD PlayerWindow = 0x70, WindowConsole = 0x40, Owner = 0x20, EngineConsoleClass = 0xF8, EngineWindow = 0x788;

    static bool ready;

    static bool IsKindOf(BYTE* kind, const Target& getClass)
    {
        BYTE* wanted = ((BYTE* (*)())(getClass.at))();
        for (; kind; kind = *(BYTE**)(kind + ClassParent))
        {
            if (kind == wanted) return true;
        }
        return false;
    }

    // Local fights and the menus, unless the player is waiting for an online match.
    static bool Allowed()
    {
        BYTE* world = *(BYTE**)World;
        BYTE* state = world ? *(BYTE**)(world + WorldGameState) : nullptr;
        BYTE* game = *(BYTE**)modeOwner;
        if (!game || !state) return false;
        if (IsA(state, BattleStateClass)) return WalkArea::Offline(ReadSession(game, state));
        return game[0x2f0] == WalkArea::Menu && !WaitingForMatch(game);
    }

    static void Update(BYTE* player)
    {
        if (!ready || !player) return;
        static BYTE *window, *own, *refused;
        BYTE* now = *(BYTE**)(player + PlayerWindow);
        if (!now || now == refused) return;

        BYTE*& slot = *(BYTE**)(now + WindowConsole);
        bool allowed = Allowed();
        if (now == window && own && slot == own)
        {
            if (allowed) return;
            // The engine clears away objects nothing points to.
            slot = own = nullptr;
            Log("Unreal console: closed outside local play");
            return;
        }
        if (!allowed || slot) return;

        BYTE* engine = *(BYTE**)(now + Owner);
        BYTE* kind = engine && IsA(now, WindowClass) && *(BYTE**)(engine + EngineWindow) == now ? *(BYTE**)(engine + EngineConsoleClass) : nullptr;
        BYTE* made = IsKindOf(kind, ConsoleClass) ? ((BYTE* (*)(BYTE*, BYTE*))Create.at)(kind, now) : nullptr;
        if (!made || *(BYTE**)(made + ObjectClass) != kind || *(BYTE**)(made + Owner) != now)
        {
            refused = now;
            Log("Unreal console: the game would not create one (%s)", kind ? "creation failed" : "no console class");
            return;
        }
        window = now;
        slot = own = made;
        Log("Unreal console: ready, open it with the ~ key");
    }

    static void Install()
    {
        if (!GetPrivateProfileIntA("General", "EnableConsole", 1, g_iniPath))
        {
            Log("Unreal console: EnableConsole=0, left off");
            return;
        }
        ready = InstallFeature("Unreal console", { Require("game mode", modeOwner != nullptr), Require(Create), Require(ConsoleClass), Require(WindowClass) });
    }
}
