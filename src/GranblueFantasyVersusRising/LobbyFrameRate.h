#pragma once

// The public lobby has its own world subsystem. Its first callback sets the
// engine to 30 Hz. Its second restores 60 Hz and is shared with Grand Bruise.
namespace Lobby
{
    static Target Start = { "public lobby clock", "48 8B 05 ? ? ? ? 48 85 C0 74 0A C7 80 ? ? ? ? 00 00 F0 41 C3" };
    static Target Stop = { "restore game clock", "48 8B 05 ? ? ? ? 48 85 C0 74 0A C7 80 ? ? ? ? 00 00 70 42 C3" };
    static Target Update = { "engine frame timing", "48 89 4C 24 08 55 57 48 8D 6C 24 B1 48 81 EC E8 00 00 00 48 8B F9 48 8B 89 ? ? ? ? 48 85 C9" };
    static Target Limit = { "game frame rate limit", "48 83 EC 58 48 63 81 ? ? ? ? 45 33 D2 0F 29 74 24 40 0F 57 F6 48 89 74 24 68 41 0F B6 F0" };
    // The engine calls GetMaxTickRate, then substitutes FixedFrameRate
    // when bUseFixedFrameRate is set.
    static Target SelectRate = { "fixed frame rate selection",
        "48 8B 07 41 B0 01 0F 28 CF 48 8B CF FF 90 ? ? ? ? F6 87 ? ? ? ? 40 44 0F 28 D8 74 09 F3 44 0F 10 9F ? ? ? ?" };
    static Target Move = { "lobby avatar movement",
        "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 40 48 8B 01 49 8B D9 0F 29 74 24 30 41 8B F8 "
        "0F 29 7C 24 20 48 8B F1 0F 28 F9 FF 90 ? ? ? ? 4C 8B CB 44 8B C7 0F 28 CF 48 8B CE E8 ? ? ? ? 48 8B 9E 58 01 00 00" };
    static Target Jump = { "avatar jump input", "83 89 30 03 00 00 04 C7 81 34 03 00 00 00 00 00 00 C3" };
    static Target Landing = { "avatar landing",
        "83 EF 01 0F 84 ? ? ? ? 83 EF 01 0F 84 ? ? ? ? 83 FF 01 0F 85 ? ? ? ? 39 BB 04 0B 00 00 0F 85 ? ? ? ?" };

    static void (*start)(BYTE*, void*);
    static void (*stop)(BYTE*);
    static void (*update)(BYTE*);
    static float (*limit)(BYTE*, float, bool);
    static void (*move)(BYTE*, float, int, void*);
    static BYTE** engineSlot;
    static DWORD flags, fixed, limitSlot;
    static constexpr BYTE useFixed = 0x40;
    static constexpr int stock = 30;
    static volatile LONG setting = stock;
    static BYTE* owner;
    static BYTE* world;
    static int applied = -1;

    // Jump force and the slide after a dive depend on the number of movement
    // updates. Give the local avatar its first step immediately, then wait for
    // the next 30 Hz step. Keep track of the time already simulated so that
    // landing between steps doesn't add time to the first step on foot.
    struct AirClock
    {
        static constexpr float step = 1.0f / stock;
        BYTE* component;
        float wait;

        bool Due(BYTE* current, float elapsed)
        {
            if (component != current)
            {
                component = current;
                wait = 0;
            }
            if (elapsed >= step)
            {
                // Never replay several input steps after a stall.
                wait = max(0.0f, wait + step - elapsed);
                return true;
            }
            bool due = wait <= 0.0001f;
            wait += (due ? step : 0.0f) - elapsed;
            return due;
        }

        bool Finish(BYTE* current, float& elapsed)
        {
            if (component == current)
            {
                wait -= elapsed;
                if (wait >= -0.0001f) return false;
                elapsed = -wait;
            }
            *this = {};
            return true;
        }
    };
    static AirClock air;

    static int Parse(const char* text)
    {
        if (!_stricmp(text, "Unlimited")) return 0;
        int value = 0;
        for (; *text; ++text)
        {
            if (*text < '0' || *text > '9') return stock;
            value = value * 10 + *text - '0';
            if (value > 1000) return stock;
        }
        return value >= stock ? value : stock;
    }

    static void ReadSetting()
    {
        char value[32];
        GetPrivateProfileStringA("General", "LobbyFPS", "30", value, sizeof(value), g_iniPath);
        int rate = Parse(value);
        static bool first = true;
        if (!first && rate == setting) return;
        first = false;
        InterlockedExchange(&setting, rate);
        if (rate) Log("LobbyFPS: %d. Public lobbies only.", rate);
        else Log("LobbyFPS: Unlimited. Public lobbies only.");
    }

    static bool Resolve()
    {
        if (!Found(Start) || !Found(Stop) || !Found(Update) || !Found(Limit) || !Found(SelectRate)) return false;
        BYTE* slot = AddressIn(Start, 3, sizeof(void*));
        if (!slot || slot != AddressIn(Stop, 3, sizeof(void*))) return false;
        engineSlot = (BYTE**)slot;
        fixed = *(DWORD*)(Start.at + 14);
        flags = *(DWORD*)(SelectRate.at + 20);
        limitSlot = *(DWORD*)(SelectRate.at + 14);
        return fixed >= 0x100 && fixed < 0x2000 && !(fixed & 3) && flags == fixed - 4 &&
            fixed == *(DWORD*)(Stop.at + 14) && fixed == *(DWORD*)(SelectRate.at + 36) &&
            limitSlot == 0x2C8 && SelectRate.at > Update.at && SelectRate.at - Update.at < 0x400;
    }

    static void StartHook(BYTE* subsystem, void* collection)
    {
        start(subsystem, collection);
        // Slots in UABLobbySubsystem. Both callbacks must belong to the same
        // object. Its UObject outer is the world that owns this subsystem.
        BYTE** table = *(BYTE***)subsystem;
        if (table[0x278 / sizeof(void*)] != Start.at || table[0x280 / sizeof(void*)] != Stop.at) return;
        owner = subsystem;
        world = *(BYTE**)(subsystem + 0x20);
        applied = -1;
        air = {};
        Log("Public lobby entered");
    }

    static void StopHook(BYTE* subsystem)
    {
        if (owner == subsystem)
        {
            owner = world = nullptr;
            applied = -1;
            air = {};
            Log("Public lobby left. Restoring the game clock.");
        }
        stop(subsystem);
    }

    // Limit the override to the engine's time calculation on this thread.
    // Leave all other queries, game settings and fixed rates alone.
    static thread_local BYTE* timingEngine;
    static thread_local int timingRate;
    static float LimitHook(BYTE* engine, float delta, bool smoothing)
    {
        float normal = limit(engine, delta, smoothing);
        return engine && engine == timingEngine ? (float)timingRate : normal;
    }

    // Use elapsed time even if a frame misses its target. Raising the
    // fixed rate instead would slow play on machines below that rate.
    static void UpdateAt(BYTE* engine, int rate)
    {
        timingEngine = engine;
        timingRate = rate;
        engine[flags] &= ~useFixed;
        update(engine);
        engine[flags] |= useFixed;
        timingEngine = nullptr;
    }

    static bool Active(BYTE* engine)
    {
        return owner && world && world == *(BYTE**)World && engine && engine == *engineSlot &&
            (engine[flags] & useFixed) && *(float*)(engine + fixed) == stock &&
            (*(BYTE***)engine)[limitSlot / sizeof(void*)] == Limit.at;
    }

    static bool LocalAvatar(BYTE* component, BYTE* avatar)
    {
        if (!avatar || !world || world != *(BYTE**)World) return false;
        BYTE* instance = *(BYTE**)(world + 0x180);
        if (!instance || *(int*)(instance + 0x40) != 1) return false;
        BYTE** players = *(BYTE***)(instance + 0x38);
        BYTE* controller = players && *players ? *(BYTE**)(*players + 0x30) : nullptr;
        return controller && *(BYTE**)(controller + 0x258) == avatar &&
            *(BYTE**)(avatar + 0x290) == component && (*(BYTE***)avatar)[0x7A0 / sizeof(void*)] == Jump.at;
    }

    static void MoveHook(BYTE* component, float elapsed, int tick, void* task)
    {
        if (applied >= 0 && applied != stock && elapsed > 0)
        {
            BYTE* avatar = *(BYTE**)(component + 0x158);
            if (LocalAvatar(component, avatar))
            {
                const int action = *(int*)(component + 0xB04);
                if ((avatar[0x330] & 4) || component[0x178] == 3 || action == 1 || action == 2)
                {
                    if (!air.Due(component, elapsed)) return;
                    elapsed = AirClock::step;
                }
                else if (!air.Finish(component, elapsed)) return;
            }
        }
        else air = {};
        move(component, elapsed, tick, task);
    }

    static unsigned sampleFrames, samples;
    static LARGE_INTEGER since;
    static bool focused;

    static void UpdateHook(BYTE* engine)
    {
        if (!Active(engine))
        {
            applied = -1;
            const bool fights = engine && engine == *engineSlot && (engine[flags] & useFixed) && *(float*)(engine + fixed) == 60;
            const int rate = Battle::FrameLimit(*(BYTE**)World, fights);
            return rate < 0 ? update(engine) : UpdateAt(engine, rate);
        }
        const int rate = setting;
        if (rate != applied)
        {
            applied = rate;
            sampleFrames = samples = 0;
            since = {};
            Log("Public lobby timing: %d FPS (0 = Unlimited), original fixed rate %.2f.", rate, *(float*)(engine + fixed));
        }
        if (rate == stock) return update(engine);
        UpdateAt(engine, rate);
    }

    // Count viewport draws for a bounded period after each setting change.
    static void Draw()
    {
        if (applied < 0 || samples >= 16) return;
        LARGE_INTEGER now, frequency;
        QueryPerformanceCounter(&now);
        QueryPerformanceFrequency(&frequency);
        bool active = g_window && GetActiveWindow() == g_window && !IsIconic(g_window);
        if (!since.QuadPart)
        {
            since = now;
            focused = active;
            return;
        }
        focused &= active;
        ++sampleFrames;
        double seconds = (double)(now.QuadPart - since.QuadPart) / frequency.QuadPart;
        if (seconds < 2.0) return;
        Log("Lobby sample: rate=%d engine=%.2f frames=%u seconds=%.4f focused=%d", applied,
            *(float*)(*engineSlot + fixed), sampleFrames, seconds, (int)focused);
        ++samples;
        since = now;
        sampleFrames = 0;
        focused = active;
    }

    static void Install()
    {
        InstallFeature("Public lobby frame rate", {
            Require("world address", World != nullptr), Require("lobby timing fields", Resolve()),
            Require(Jump), Require(Landing), Detour(Move, MoveHook, &move),
            Detour(Stop, StopHook, &stop), Detour(Limit, LimitHook, &limit),
            Detour(Update, UpdateHook, &update), Detour(Start, StartHook, &start) });
    }
}
