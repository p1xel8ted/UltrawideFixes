#pragma once
#include "MeterLayout.h"

namespace Selection
{
    using namespace LionUI;

    struct List
    {
        BYTE** data;
        int count, capacity;
        bool valid(int limit) const
        {
            return data && !(uintptr_t(data) % 8) && count > 0 && count <= capacity && capacity <= limit;
        }
    };

    struct Size { int width, height; };
    struct Vector { double x, y; };
    struct Plane { BYTE* component; BYTE* box; };
    struct Layout { Plane back, front; BYTE* mask; };

    static BYTE* Child(BYTE* parent, const char* type, const char* slotType, const char* name = nullptr)
    {
        if (!parent) return nullptr;
        auto children = Read<List>(parent, 0x178);
        if (!children.valid(32)) return nullptr;
        for (int i = 0; i < children.count; ++i)
        {
            auto slot = children.data[i];
            if (!Is(slot, slotType) || Ref(slot, 0x28) != parent) continue;
            auto child = Ref(slot, 0x30);
            if (Slot(child, type, slotType) == slot && (!name || Named(child, name))) return child;
        }
        return nullptr;
    }

    // PregameContent has separate world-space background and foreground
    // widgets. Both wrap their authored 1920x1080 panels in a scale box.
    static Plane FindPlane(BYTE* actor, bool front)
    {
        auto components = Read<List>(actor, 0x3E8);
        if (!components.valid(16)) return {};
        for (int i = 0; i < components.count; ++i)
        {
            auto c = components.data[i];
            if (!Is(c, "WidgetComponent") || Ref(c, 0x20) != actor ||
                !Named(c, front ? "ForegroundWidget" : "BackgroundWidget") ||
                Ref(c, 0xB0) != Ref(actor, 0x258) || Read<BYTE>(c, 0x560) || Read<BYTE>(c, 0x595)) continue;
            auto widget = Ref(c, 0x670);
            if (!Is(widget, front ? "WBP_PregameForegroundContainer_C" : "WBP_PregameBackgroundContainer_C"))
                continue;
            auto root = Ref(Ref(widget, 0x278), 0x30);
            if (front && Is(root, "Overlay")) root = Child(root, "ScaleBox", "OverlaySlot");
            if (!Is(root, "ScaleBox")) continue;
            auto box = Child(root, "SizeBox", "ScaleBoxSlot");
            if (box && (Read<BYTE>(box, 0x1C0) & 3) == 3 && Read<float>(box, 0x1A0) == 1920)
                return { c, box };
        }
        return {};
    }

    static bool IsMask(BYTE* actor)
    {
        // "Screen Shake Bleed Bot" is the only MI_Band_Fill plane in this
        // level. Its top at Z=-359.89 is just inside the stock view.
        auto mesh = Ref(actor, 0x400);
        if (!Is(mesh, "StaticMeshComponent") || mesh != Ref(actor, 0x258) || Ref(mesh, 0x20) != actor ||
            !Named(Ref(mesh, 0x570), "Plane") || std::abs(Read<double>(mesh, 0x138) + 409.88913) > 0.01 ||
            Read<double>(mesh, 0x128) != -1500 || Read<double>(mesh, 0x160) != 20) return false;
        auto materials = Read<List>(mesh, 0x528);
        return materials.valid(8) && materials.count == 1 && Named(materials.data[0], "MI_Band_Fill");
    }

    static bool Locate(BYTE* player, Layout& result)
    {
        __try
        {
            auto world = Ref(g_base, 0xB1DDC68);
            if (!Live(world) || Ref(world, 0x1D8) != Ref(Ref(player, 0x78), 0x80)) return false;
            const auto levels = Read<List>(world, 0x178);
            if (!levels.valid(1024)) return false;
            for (int i = 0; i < levels.count; ++i)
            {
                auto level = levels.data[i];
                if (!Is(level, "Level") || Ref(level, 0xC0) != world || !(Read<BYTE>(level, 0x234) & 0x20) ||
                    !Named(Ref(level, 0x20), "PregameContent")) continue;
                const auto actors = Read<List>(level, 0xA0);
                if (!actors.valid(2048)) return false;
                for (int j = 0; j < actors.count; ++j)
                {
                    auto actor = actors.data[j];
                    if (!Live(actor) || Ref(actor, 0x20) != level || (Read<BYTE>(actor, 0x114) & 1)) continue;
                    if (Is(actor, "PregameBackground_C")) result.back = FindPlane(actor, false);
                    else if (Is(actor, "PregameForeground_C")) result.front = FindPlane(actor, true);
                    else if (Is(actor, "StaticMeshActor") && IsMask(actor)) result.mask = actor;
                }
                return true;
            }
        }
        __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            // A streaming level was removed during the read.
        }
        return false;
    }

    static bool HasHeight(Plane plane, int width, int height)
    {
        return Read<Size>(plane.component, 0x570).height == Lion::DrawHeight(width, height) &&
            Read<float>(plane.box, 0x1A4) == float(height);
    }

    static bool Hidden(BYTE* mask) { return (Read<BYTE>(mask, 0x58) & 0x80) != 0; }

    // Put the original 1080-unit controls inside the taller foreground.
    // The background and the transition cover are outside this slot.
    static bool FitControls(Plane front, int height)
    {
        auto panel = Child(front.box, "Overlay", "SizeBoxSlot");
        if (!panel || !Named(Child(panel, "CommonActivatableWidgetSwitcher", "OverlaySlot"),
            "MainWidgetSwitcher")) return false;
        auto slot = Slot(panel, "Overlay", "SizeBoxSlot");
        if (!slot || Ref(slot, 0x28) != front.box || Read<WORD>(slot, 0x58) != 0 ||
            Ref(Ref(slot, 0), 0x268) != g_base + 0x13C0A50) return false;

        static thread_local int owner;
        static thread_local Lion::Padding last{};
        const int index = Read<int>(slot, 0xC);
        const auto current = Read<Lion::Padding>(slot, 0x38);
        if (!Lion::Same(current, {}) && (owner != index || !Lion::Same(current, last))) return false;
        const auto desired = Lion::ControlPadding(height);
        if (Lion::Same(current, desired)) return true;
        auto setter = Setter(Ref(slot, 0x10), "SetPadding", sizeof(desired), 0x31B8C90);
        if (!setter) return false;
        auto args = desired;
        reinterpret_cast<ProcessEvent>(g_base + 0x13C0A50)(slot, setter, &args);
        if (!Lion::Same(Read<Lion::Padding>(slot, 0x38), desired))
        {
            Log("Selection controls did not accept the vertical padding.");
            return false;
        }
        owner = index;
        last = desired;
        Log("Selection controls keep 1920x1080 with %.1f units above and below, previously %.1f.",
            desired.top, current.top);
        return true;
    }

    static bool Apply(Layout layout, int width, int height, int previous)
    {
        auto mask = layout.mask;
        auto actor = Ref(Ref(mask, 0x10), 0x40);
        if (!Named(actor, "Actor") || Ref(Ref(mask, 0), 0x268) != g_base + 0x33F2750) return false;
        auto hide = Setter(actor, "SetActorHiddenInGame", sizeof(bool), 0x34071E0);
        auto draw = Setter(Ref(layout.back.component, 0x10), "SetDrawSize", sizeof(Vector), 0x31B45C0);
        auto size = Setter(Ref(layout.back.box, 0x10), "SetHeightOverride", sizeof(float), 0x31B5990);
        if (!hide || !draw || !size) return false;
        for (auto plane : {layout.back, layout.front})
        {
            if (Ref(Ref(plane.component, 0), 0x268) != g_base + 0x13C0A50 ||
                Ref(Ref(plane.box, 0), 0x268) != g_base + 0x13C0A50) return false;
        }
        auto dispatch = reinterpret_cast<ProcessEvent>(g_base + 0x13C0A50);
        auto change = [&](int value) {
            for (auto plane : {layout.back, layout.front})
            {
                Vector target{ double(width), double(Lion::DrawHeight(width, value)) };
                float overrideHeight = float(value);
                dispatch(plane.component, draw, &target);
                dispatch(plane.box, size, &overrideHeight);
            }
            bool hidden = value != 1080;
            reinterpret_cast<ProcessEvent>(g_base + 0x33F2750)(mask, hide, &hidden);
            return HasHeight(layout.front, width, value) && HasHeight(layout.back, width, value) && Hidden(mask) == hidden;
        };
        if (change(height)) return true;
        if (!change(previous)) Log("Selection layout rollback incomplete");
        return false;
    }

    static void Fit(BYTE* player, NativeDisplay::Frame& frame, bool (*fitArt)(BYTE*, int))
    {
        static thread_local int last = 1080, owner = 0;
        static thread_local bool failed, reported;
        static thread_local bool restoreArt;
        const auto height = Lion::SelectionHeight(frame.client);
        if (!enabled || !height || (height == 1080 && last == 1080 && !restoreArt)) return;
        Layout layout{};
        if (!Locate(player, layout)) return;
        if (!layout.mask || !layout.back.box || !layout.front.box)
        {
            if (!reported) Log("Selection layout incomplete (mask %d, background %d, foreground %d)",
                !!layout.mask, !!layout.back.box, !!layout.front.box);
            reported = true;
            return;
        }
        const auto index = Read<int>(layout.mask, 0xC);
        if (owner != index)
        {
            owner = index;
            last = 1080;
            failed = reported = restoreArt = false;
        }
        if (failed) return;
        auto back = Read<Size>(layout.back.component, 0x570);
        auto front = Read<Size>(layout.front.component, 0x570);
        int width = back.width;
        if (width < 320 || width > 8192 || width != front.width || back.height != front.height) return;
        if (HasHeight(layout.back, width, 1080) && HasHeight(layout.front, width, 1080) && !Hidden(layout.mask))
            last = 1080;
        // A window resize can reset the draw sizes independently of Slate.
        if (Read<float>(layout.back.box, 0x1A4) != float(last) || Read<float>(layout.front.box, 0x1A4) != float(last) ||
            Hidden(layout.mask) != (last != 1080) ||
            (back.height != Lion::DrawHeight(width, last) && back.height != Lion::DrawHeight(width, 1080))) return;
        if (last != height || back.height != Lion::DrawHeight(width, height))
        {
            if (!Apply(layout, width, height, last))
            {
                failed = true;
                Log("Selection layout skipped, unexpected widget or actor setter");
                return;
            }
            last = height;
            Log("Selection background and foreground 1920x%d, targets %dx%d, bottom mask %s", height,
                width, Lion::DrawHeight(width, height),
                height == 1080 ? "restored" : "hidden");
        }
        const bool fitted = FitControls(layout.front, height);
        if (!fitted && !reported)
        {
            Log("Selection controls left in the game's layout. The foreground slot did not match.");
            reported = true;
        }
        frame.menu = NativeDisplay::fitted(frame.client, {0, 0, 1920, fitted ? 1080.0 : double(height)});
        // A switcher may be between screens on the first frame back at 16:9.
        restoreArt = !fitArt(layout.back.box, height) && height == 1080;
    }
}
