#pragma once
#include <UnrealSlot.h>
#include "Hud.h"

namespace LionUI
{
    static UnrealSlot::Reader slots;
    static bool enabled;

    // Object fields and FNamePool layout for Lion 1.3.3. All widget lookups
    // run in the scene view callback on the game thread.
    template<typename T>
    static T Read(BYTE* object, size_t offset)
    {
        T value;
        memcpy(&value, object + offset, sizeof(value));
        return value;
    }

    static BYTE* Ref(BYTE* owner, size_t offset)
    {
        if (!owner) return nullptr;
        auto p = Read<BYTE*>(owner, offset);
        return uintptr_t(p) % 8 ? nullptr : p;
    }

    static bool Live(BYTE* object)
    {
        constexpr DWORD unavailable = 0x10 | 0x20 | 0x8000 | 0x10000; // template or destroying
        return object && !(Read<DWORD>(object, 8) & unavailable) && Read<int>(object, 0xC) > 0;
    }

    // Narrow names only, which covers every name the fix looks for.
    static int NameText(DWORD id, const char*& text)
    {
        text = "";
        const DWORD block = id >> 16;
        auto pool = g_base + 0xAFA0800;
        if (block >= 8192 || block > Read<DWORD>(pool, 8)) return 0;
        auto data = Ref(pool, 0x10 + block * 8);
        if (!data) return 0;
        auto entry = data + 2 * (id & 0xFFFF);
        const WORD header = Read<WORD>(entry, 0);
        if (header & 1) return 0;
        text = reinterpret_cast<const char*>(entry + 2);
        return header >> 6;
    }

    static bool NameEquals(DWORD id, const char* name)
    {
        const char* text;
        const int length = NameText(id, text);
        return length > 0 && length == int(strlen(name)) && !memcmp(text, name, length);
    }

    static bool Named(BYTE* object, const char* name)
    {
        return object && NameEquals(Read<DWORD>(object, 0x18), name);
    }

    static bool Is(BYTE* object, const char* type)
    {
        return Live(object) && Named(Ref(object, 0x10), type);
    }

    static BYTE* Slot(BYTE* widget, const char* type, const char* slotType)
    {
        return static_cast<BYTE*>(slots.get(widget, [=](void*) {
            return Is(widget, type) && Is(Ref(widget, 0x30), slotType);
        }));
    }

    // Use native setters so Unreal also updates the underlying Slate layout
    // and scene proxies. Validate the reflected signature and implementation.
    static BYTE* Setter(BYTE* type, const char* name, size_t size, DWORD rva, BYTE count = 1)
    {
        auto field = Ref(type, 0x48);
        for (int i = 0; field && i < 512; ++i, field = Ref(field, 0x28))
        {
            if (Named(field, name) && Is(field, "Function") && Ref(field, 0x20) == type &&
                (Read<DWORD>(field, 0xB8) & 0x400) && Read<BYTE>(field, 0xBC) == count &&
                Read<WORD>(field, 0xBE) == size && Read<WORD>(field, 0xC0) == 0xFFFF &&
                Ref(field, 0xE0) == g_base + rva) return field;
        }
        return nullptr;
    }

    using ProcessEvent = void (*)(void*, void*, void*);

    static BYTE* GameManager(BYTE* player)
    {
        auto instance = Ref(Ref(player, 0x78), 0x80);
        if (!Is(instance, "LionGameInstanceBP_C")) return nullptr;
        auto game = Ref(instance, 0x220);
        if (!Is(game, "LionGame")) return nullptr;
        auto tick = Ref(game, 0xD8);
        if (!Live(tick)) return nullptr;
        auto manager = Ref(tick, 0x28);
        if (!Is(manager, "LionGameManagerBP_C") || !Ref(player, 0x30) ||
            Ref(manager, 0x738) != Ref(player, 0x30)) return nullptr;
        return manager;
    }
}

namespace Meters
{
    using namespace LionUI;

    static BYTE* TeamRow(BYTE* meter)
    {
        auto overlay = Ref(Slot(meter, "WBP_TeamSuperMeters_C", "OverlaySlot"), 0x28);
        return Ref(Slot(overlay, "Overlay", "HorizontalBoxSlot"), 0x28);
    }

    // Both teams must belong to the same row under the foreground's root
    // canvas. Keep the sibling overlays and the camera-mounted HUD separate.
    static BYTE* MeterSlot(BYTE* player)
    {
        auto manager = GameManager(player);
        if (!manager) return nullptr;
        auto instance = Ref(Ref(player, 0x78), 0x80);
        auto hud = Ref(manager, 0xCD8);
        if (!Is(hud, "MainGameplayHUDForeground_C") || Ref(hud, 0x20) != instance) return nullptr;

        auto first = Ref(hud, 0x318);
        auto second = Ref(hud, 0x320);
        if (!Named(first, "SuperMeters_Team1") || !Named(second, "SuperMeters_Team2")) return nullptr;
        auto row = TeamRow(first);
        if (!row || row != TeamRow(second)) return nullptr;
        auto column = Ref(Slot(row, "HorizontalBox", "VerticalBoxSlot"), 0x28);
        auto scale = Ref(Slot(column, "VerticalBox", "ScaleBoxSlot"), 0x28);
        auto slot = Slot(scale, "ScaleBox", "CanvasPanelSlot");
        auto root = Ref(Ref(hud, 0x278), 0x30);
        if (!slot || !Is(root, "CanvasPanel") || Ref(slot, 0x28) != root ||
            Read<BYTE>(slot, 0x78) || Read<BYTE>(scale, 0x190) != 2) return nullptr;
        return slot;
    }

    static BYTE* TryMeterSlot(BYTE* player)
    {
        __try
        {
            return MeterSlot(player);
        }
        __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            // A level transition can leave part of the widget tree unavailable.
            return nullptr;
        }
    }

    static void Fit(BYTE* player, NativeDisplay::Frame& frame)
    {
        Lion::Anchors desired;
        if (!enabled || !Lion::MeterAnchors(frame.client, desired)) return;
        auto slot = TryMeterSlot(player);
        if (!slot) return;

        // The generated slot name and object index identify this allocation.
        // Keep neither the widget nor the slot alive across map changes.
        static thread_local int index;
        static thread_local DWORD number;
        static thread_local unsigned rebuild;
        static thread_local Lion::Anchors last;
        static thread_local bool failed;
        const int currentIndex = Read<int>(slot, 0xC);
        const auto currentNumber = Read<DWORD>(slot, 0x1C);
        if (index != currentIndex || number != currentNumber)
        {
            ++rebuild;
            index = currentIndex;
            number = currentNumber;
            last = {};
            failed = false;
        }
        const auto current = Read<Lion::Anchors>(slot, 0x48);
        if (failed || !Lion::CanAdjust(current, last)) return;
        if (!Lion::Same(current, desired))
        {
            auto setter = Setter(Ref(slot, 0x10), "SetAnchors", sizeof(Lion::Anchors), 0x3143580);
            auto dispatch = Ref(Ref(slot, 0), 0x268);
            if (!setter || dispatch != g_base + 0x13C0A50)
            {
                Log("Meter layout skipped, UMG setter did not match");
                failed = true;
                return;
            }
            auto args = desired;
            reinterpret_cast<ProcessEvent>(dispatch)(slot, setter, &args);
            if (!Lion::Same(Read<Lion::Anchors>(slot, 0x48), desired))
            {
                Log("Meter layout skipped, UMG did not accept the anchors");
                failed = true;
                return;
            }
            last = desired;
        }
        frame.hud = NativeDisplay::fitted(frame.client, { 0, 0, 1920, 1080 });
        frame.rebuild = rebuild;
    }
}
