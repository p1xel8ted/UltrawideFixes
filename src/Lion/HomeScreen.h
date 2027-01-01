#pragma once
#include "Backdrops.h"

// The main menu draws its champion in a small 3D level. The artwork behind is
// one flat panel, only just big enough for a 16:9 view.
namespace HomeScreen
{
    using namespace LionUI;

    struct Size { double x, y, z; };

    static bool Same(Size a, Size b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

    static BYTE* Panel(BYTE* actor)
    {
        const auto parts = Read<Selection::List>(actor, 0x3E8);
        if (!parts.valid(16)) return nullptr;
        for (int i = 0; i < parts.count; ++i)
        {
            auto part = parts.data[i];
            if (Is(part, "WidgetComponent") && Named(part, "Widget") && Ref(part, 0x20) == actor &&
                Ref(part, 0xB0) == Ref(actor, 0x258)) return part;
        }
        return nullptr;
    }

    // Every champion and skin has its own level, all with the same panel.
    static bool IsHome(BYTE* level)
    {
        constexpr char prefix[] = "MAP_HomeScreen_";
        auto map = Ref(level, 0x20);
        const char* text;
        return map && NameText(Read<DWORD>(map, 0x18), text) > int(sizeof(prefix) - 1) &&
            !memcmp(text, prefix, sizeof(prefix) - 1);
    }

    static void FitPanel(BYTE* panel, double scale)
    {
        static int index;
        static DWORD number;
        static Size last;
        static bool failed;
        if (Read<int>(panel, 0xC) != index || Read<DWORD>(panel, 0x1C) != number)
        {
            index = Read<int>(panel, 0xC);
            number = Read<DWORD>(panel, 0x1C);
            last = { 1, 1, 1 };
            failed = false;
        }
        const Size desired{ 1, scale, scale }, before = Read<Size>(panel, 0x158);
        if (failed || Same(before, desired)) return;
        failed = true;
        if (!Same(before, last))
        {
            Log("Main menu backdrop left alone, its scale is already %.4fx%.4f.", before.y, before.z);
            return;
        }
        auto type = Ref(panel, 0x10);
        for (int i = 0; type && i < 12 && !Named(type, "SceneComponent"); ++i) type = Ref(type, 0x40);
        auto setter = Named(type, "SceneComponent") && Ref(Ref(panel, 0), 0x268) == g_base + 0x13C0A50 ?
            Setter(type, "SetRelativeScale3D", sizeof(Size), 0x339D420) : nullptr;
        if (!setter)
        {
            Log("Main menu backdrop left alone because its setter did not match.");
            return;
        }
        auto args = desired;
        reinterpret_cast<ProcessEvent>(g_base + 0x13C0A50)(panel, setter, &args);
        if (!Same(Read<Size>(panel, 0x158), desired))
        {
            Log("Main menu backdrop did not accept the scale %.4f.", scale);
            return;
        }
        failed = false;
        last = desired;
        Log("Main menu backdrop scale %.4f to %.4f.", before.y, desired.y);
    }

    static void Fit(BYTE* player, NativeDisplay::Frame& frame)
    {
        Lion::Scale window;
        if (!enabled || !Lion::BackdropScale(frame.client, window)) return;
        // The camera is turned slightly, so the far side needs a little more.
        const double cover = Lion::FillWindow(window, Lion::Fill::Cover).scale.y, scale = cover > 1 ? cover * 1.02 : 1;
        __try
        {
            auto world = Ref(g_base, 0xB1DDC68);
            if (!Live(world) || Ref(world, 0x1D8) != Ref(Ref(player, 0x78), 0x80)) return;
            const auto levels = Read<Selection::List>(world, 0x178);
            if (!levels.valid(1024)) return;
            for (int i = 0; i < levels.count; ++i)
            {
                auto level = levels.data[i];
                if (!Is(level, "Level") || !(Read<BYTE>(level, 0x234) & 0x20) || !IsHome(level)) continue;
                const auto actors = Read<Selection::List>(level, 0xA0);
                if (!actors.valid(2048)) continue;
                for (int j = 0; j < actors.count; ++j)
                {
                    auto actor = actors.data[j];
                    if (!Is(actor, "BP_WidgetBackground_Default_C")) continue;
                    if (auto panel = Panel(actor)) FitPanel(panel, scale);
                }
            }
        }
        __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            // The level was removed while it was being read.
        }
    }
}
