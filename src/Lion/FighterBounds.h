#pragma once
#include "Movement.h"
#include "MovementSettings.h"
#include "MeterLayout.h"

namespace FighterBounds
{
    using namespace LionUI;
    using Lion::Unit;

    // The native getter belongs to the game class and outlives individual
    // matches. Only the game thread with the matching manager adjusts zoom.
    constexpr DWORD GetterRva = 0x52340B0;
    using Getter = void (*)(BYTE*, BYTE*, int64_t*);
    static thread_local BYTE* boundGetter;
    static thread_local Lion::MovementBounds previous;
    static thread_local int index;
    static thread_local DWORD number;

    static bool PlayingLocally(BYTE* instance, BYTE* manager)
    {
        if (!Is(instance, "LionGameInstanceBP_C")) return false;
        auto game = Ref(instance, 0x220);
        if (!Is(game, "LionGame") || Ref(manager, 0x7A0) != game) return false;
        auto platform = Ref(instance, 0x3D8);
        if (!Is(platform, "LionOnlinePlatformSubsystem")) return false;
        // Disconnected tournament mode and IsEnabled on the 1.3.3 platform,
        // then the instance status, match state and ULionGame flags.
        return Lion::LocalFight(Read<BYTE>(platform, 0x2FC), Read<BYTE>(platform, 0x2FA),
            Read<BYTE>(instance, 0x480), Read<BYTE>(manager, 0x500),
            Read<BYTE>(game, 0x98), Read<BYTE>(game, 0x99), Read<BYTE>(game, 0x9A),
            Read<BYTE>(game, 0x9B), Read<BYTE>(game, 0x9C));
    }

    static bool SameMatch(BYTE* manager)
    {
        return Read<int>(manager, 0xC) == index && Read<DWORD>(manager, 0x1C) == number;
    }

    static void CameraSpacing(BYTE* manager, BYTE* stack, int64_t* result)
    {
        reinterpret_cast<Getter>(g_base + GetterRva)(manager, stack, result);
        if (!boundGetter || !result || !stack || previous.applied == previous.stock) return;
        __try
        {
            if (*result != previous.applied || !SameMatch(manager)) return;
            auto instance = Ref(Ref(g_base, 0xB1DDC68), 0x1D8);
            if (!PlayingLocally(instance, manager)) return;
            // Only the two zoom calculations need the original limit. The
            // midpoint must still follow both fighters across the wider view.
            auto node = Ref(stack, 0x10);
            auto owner = Ref(node, 0x20);
            if (!Named(owner, "GameplayCamera_C") && !Named(owner, "TeamfightModeGameplayCamera_C")) return;
            const bool farWidth = Named(node, "ComputeFarFrameWidth");
            if (!farWidth && !Named(node, "GetFarthestChampDistanceHorizontal")) return;
            *result = previous.stock;
            static bool seenFarWidth, seenDistance;
            auto& seen = farWidth ? seenFarWidth : seenDistance;
            if (!seen)
            {
                Log("Original spacing used by camera %s", farWidth ? "frame width" : "zoom blend");
                seen = true;
            }
        }
        __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            // Leave the game's return value intact if there is no valid Blueprint frame.
        }
    }

    static bool SpacingGetter(BYTE* field, BYTE* type)
    {
        return Is(field, "Function") && Ref(field, 0x20) == type &&
            Named(field, "GetMaxCharacterHorizontalSeparation") &&
            (Read<DWORD>(field, 0xB8) & 0x400) && Read<BYTE>(field, 0xBC) == 1 &&
            Read<WORD>(field, 0xBE) == sizeof(int64_t) && Read<WORD>(field, 0xC0) == 0;
    }

    static bool BindCamera(BYTE* manager)
    {
        auto type = Ref(Ref(manager, 0x10), 0x40);
        if (!Named(type, "LionGameManager")) return false;
        auto field = Ref(type, 0x48);
        for (int n = 0; field && n < 512; ++n, field = Ref(field, 0x28))
        {
            if (!SpacingGetter(field, type)) continue;
            void* game = g_base + GetterRva;
            void* ours = reinterpret_cast<void*>(CameraSpacing);
            auto old = InterlockedCompareExchangePointer(reinterpret_cast<void**>(field + 0xE0), ours, game);
            if (old != game && old != ours) return false;
            boundGetter = field;
            return true;
        }
        return false;
    }

    static void UnbindCamera()
    {
        auto field = boundGetter;
        if (!field) return;
        boundGetter = nullptr;
        auto type = Ref(field, 0x20);
        if (!Named(type, "LionGameManager") || !SpacingGetter(field, type)) return;
        InterlockedCompareExchangePointer(reinterpret_cast<void**>(field + 0xE0),
            g_base + GetterRva, reinterpret_cast<void*>(CameraSpacing));
    }

    static void Update(BYTE* player, int width, int height)
    {
        const int percent = MovementSettings::Percent();
        const bool wide = percent > 0 && width * 9 > height * 16;
        if (!enabled || (!wide && !boundGetter && previous.applied == previous.stock)) return;
        __try
        {
            auto manager = GameManager(player);
            if (!manager)
            {
                UnbindCamera();
                return;
            }
            if (!SameMatch(manager))
            {
                index = Read<int>(manager, 0xC);
                number = Read<DWORD>(manager, 0x1C);
                previous = {};
            }

            int64_t farWidth = 0, arena = 0;
            const bool local = wide && PlayingLocally(Ref(Ref(player, 0x78), 0x80), manager);
            if (local)
            {
                static bool reported;
                if (!reported)
                {
                    Log("WideWalkArea: confirmed local play in disconnected tournament mode.");
                    reported = true;
                }
                auto level = Ref(manager, 0x790);
                auto settings = Live(level) && Ref(level, 0x4B0) == manager ? Ref(level, 0x4C8) : nullptr;
                if (Live(settings))
                {
                    const auto left = Read<int64_t>(settings, 0x68);
                    const auto right = Read<int64_t>(settings, 0x70);
                    if (left >= -50000 * Unit && right <= 50000 * Unit && left < right) arena = right - left;
                }
                auto cameras = Ref(manager, 0x720);
                auto camera = Live(cameras) ? Ref(cameras, 0x2868) : nullptr;
                if (Is(camera, "GameplayCamera_C") || Is(camera, "TeamfightModeGameplayCamera_C"))
                {
                    auto constants = Ref(camera, 0xD80);
                    if (Live(constants)) farWidth = Read<int64_t>(constants, 0x60);
                }
            }

            const auto current = Read<int64_t>(manager, 0x6B0);
            const auto next = previous.next(current, farWidth, arena, width, height, percent);
            const bool requested = next.stock != next.applied;
            if (requested && !boundGetter && !BindCamera(manager))
            {
                static bool warned;
                if (!warned) Log("Camera spacing getter unavailable, keeping original movement");
                warned = true;
                return;
            }
            if (current != next.applied)
            {
                // SetMaxCharacterHorizontalSeparation stores this single
                // fixed-point property. Never write either level wall.
                auto value = reinterpret_cast<LONG64*>(manager + 0x6B0);
                if (InterlockedCompareExchange64(value, next.applied, current) != current) return;
            }
            previous = next;
            if (!requested) UnbindCamera();
            if (current != next.applied)
            {
                Log("Match separation %.2f -> %.2f, read back %.2f",
                    double(current) / Unit, double(next.applied) / Unit, double(Read<int64_t>(manager, 0x6B0)) / Unit);
            }
        }
        __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            // A transition invalidated the current match.
        }
    }
}
