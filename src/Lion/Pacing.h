#pragma once
#include "FighterBounds.h"
#include "MotionSettings.h"

// Lets the picture refresh faster than the fight. The game already runs its
// fights on a fixed 60 Hz clock and only holds drawing back to match it.
namespace Pacing
{
    using namespace LionUI;

    // lion.SyncEngineFramesWithSimulationFrames, and where t.MaxFPS is kept.
    constexpr DWORD SyncRva = 0xB2FCC60;
    constexpr DWORD LimitRva = 0xB1DA160;
    constexpr DWORD ConsoleRva = 0xAF33360;
    constexpr DWORD LocalTickRva = 0x95A6418;

    // One of the game's settings, held for the length of a local fight. A new
    // value from the game is kept and is the one that goes back.
    template<typename T>
    struct Borrowed
    {
        T* at{};
        T game{}, ours{};

        void Set(T* where, T value)
        {
            if (at != where)
            {
                Restore();
                at = where;
                game = *at;
            }
            else if (*at != ours)
            {
                game = *at;
            }
            ours = value;
            if (*at != value) *at = value;
        }

        void Restore()
        {
            if (at && *at == ours) *at = game;
            at = nullptr;
        }
    };

    static Borrowed<BYTE> sync;
    static Borrowed<float> limit[2];
    static Borrowed<int> vsync[2];
    static int applied = MotionSettings::Off;

    static bool LocalMatch(BYTE* player, BYTE* manager)
    {
        if (!manager || !FighterBounds::PlayingLocally(Ref(Ref(player, 0x78), 0x80), manager)) return false;
        // Replays, netplay and spectating each have their own tick manager.
        auto tick = Ref(manager, 0x7A8);
        return Live(tick) && Ref(tick, 0) == g_base + LocalTickRva;
    }

    static int* VSyncValue()
    {
        static int* value;
        if (value) return value;
        auto console = Ref(g_base, ConsoleRva);
        if (!console) return nullptr;
        using Find = BYTE* (*)(BYTE*, const wchar_t*, bool);
        auto variable = reinterpret_cast<Find>(Ref(Ref(console, 0), 0xB8))(console, L"r.VSync", false);
        if (!variable) return nullptr;
        using Data = int* (*)(BYTE*);
        value = reinterpret_cast<Data>(Ref(Ref(variable, 0), 0x60))(variable);
        return value;
    }

    static void Stop(const char* reason)
    {
        if (applied == MotionSettings::Off) return;
        applied = MotionSettings::Off;
        sync.Restore();
        for (auto& value : limit) value.Restore();
        for (auto& value : vsync) value.Restore();
        auto rate = reinterpret_cast<float*>(Ref(g_base, LimitRva));
        Log("Motion smoothing stopped: %s. Frame sync %u, frame limit %.0f and the game's VSync are back.",
            reason, unsigned(g_base[SyncRva]), rate ? rate[0] : 0.f);
    }

    // The renderer has its own copy of both console values.
    static bool Start(int wanted)
    {
        auto rate = reinterpret_cast<float*>(Ref(g_base, LimitRva));
        auto wait = VSyncValue();
        if (!rate || !wait || g_base[SyncRva] > 1)
        {
            static bool warned;
            if (!warned) Log("Motion smoothing is off: the frame limit or VSync setting was not found.");
            warned = true;
            return false;
        }
        const bool changed = applied != wanted;
        const float cap = float(MotionSettings::Limit(wanted));
        const int wantedSync = wanted & MotionSettings::VSync ? 1 : 0;
        sync.Set(g_base + SyncRva, 0);
        for (int i = 0; i < 2; ++i)
        {
            limit[i].Set(rate + i, cap);
            vsync[i].Set(wait + i, wantedSync);
        }
        if (changed)
        {
            Log("Motion smoothing on: frame sync %u to 0, frame limit %.0f to %.0f (0 is unlimited), VSync %d to %d.",
                unsigned(sync.game), limit[0].game, cap, vsync[0].game, wantedSync);
            applied = wanted;
        }
        return true;
    }

    static bool Update(BYTE* player, BYTE* manager)
    {
        const int wanted = MotionSettings::request.load(std::memory_order_relaxed);
        if (wanted == MotionSettings::Off)
        {
            Stop("turned off");
            return false;
        }
        if (!LocalMatch(player, manager))
        {
            Stop("not in a confirmed local fight");
            return false;
        }
        return Start(wanted);
    }
}
