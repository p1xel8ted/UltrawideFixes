#pragma once
#include "SelectionLayout.h"

namespace PauseLayout
{
    using namespace LionUI;

    // The primary layout clips every screen to 16:9. Only the two panels
    // behind the pause controls should paint outside that clip.
    constexpr BYTE OwnClip = 2; // EWidgetClipping::ClipToBoundsWithoutIntersecting
    struct Layers { BYTE* blur; BYTE* background; };

    static BYTE* Root(BYTE* widget)
    {
        return Ref(Ref(widget, 0x278), 0x30);
    }

    static BYTE* FillChild(BYTE* overlay, const char* type)
    {
        if (!Is(overlay, "Overlay")) return nullptr;
        auto child = Selection::Child(overlay, type, "OverlaySlot");
        auto slot = Slot(child, type, "OverlaySlot");
        return slot && Read<WORD>(slot, 0x50) == 0 && Lion::Same(Read<Lion::Padding>(slot, 0x40), {})
            ? child : nullptr;
    }

    static Layers Find(BYTE* player)
    {
        auto manager = GameManager(player);
        auto pause = Ref(manager, 0x7B0);
        if (!Is(pause, "LionPauseManager") || Ref(pause, 0x28) != manager) return {};
        auto menus = Ref(pause, 0x48);
        if (!Is(menus, "LionGameplayMenuSubsystem") || Read<BYTE>(menus, 0x188)) return {};
        auto layout = Ref(menus, 0x200);
        if (!Is(layout, "WBP_TrainingModeLayout_C")) return {};
        auto overlay = FillChild(Root(layout), "WBP_GameplayMenusOverlay_C");
        if (!Named(overlay, "MainPauseMenuOverlay")) return {};
        auto stack = FillChild(Root(overlay), "CommonActivatableWidgetStack");
        if (!Named(stack, "Menus")) return {};
        auto nav = Ref(stack, 0x1B0); // DisplayedWidget
        if (!Is(nav, "WBP_GameplayMenuNav_C")) return {};
        auto submenu = Root(nav);
        if (!Is(submenu, "WBP_GameplayMenuSubmenuLayout_C")) return {};
        auto root = Root(submenu);
        auto blur = FillChild(root, "BackgroundBlur");
        auto bg = FillChild(root, "Border");
        if (!blur || !Named(bg, "BG") || !FillChild(root, "VerticalBox")) return {};
        return { blur, bg };
    }

    static Layers Current(BYTE* player)
    {
        __try { return Find(player); }
        __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            return {};
        }
    }

    using State = Lion::Backdrop;

    static State ReadState(BYTE* layer)
    {
        return { Read<Lion::Scale>(layer, 0xA0), Read<BYTE>(layer, 0xDB) };
    }

    static BYTE* WidgetClass(BYTE* layer)
    {
        auto content = Ref(Ref(layer, 0x10), 0x40);
        auto panel = Ref(content, 0x40);
        auto widget = Ref(panel, 0x40);
        if (!Named(content, "ContentWidget") || !Named(panel, "PanelWidget") || !Named(widget, "Widget") ||
            Ref(Ref(layer, 0), 0x268) != g_base + 0x13C0A50 ||
            !Lion::Same(Read<Lion::Scale>(layer, 0xC8), {0.5, 0.5})) return nullptr;
        return widget;
    }

    static void Fit(BYTE* player, NativeDisplay::Frame& frame)
    {
        static thread_local int blurIndex, bgIndex;
        static thread_local State last{};
        static thread_local bool failed;
        State desired{};
        if (!enabled || !Lion::BackdropScale(frame.client, desired.scale)) return;
        if (!Lion::Same(desired.scale, {})) desired.clip = OwnClip;
        if (!desired.clip && !last.clip) return;
        auto layers = Current(player);
        if (!layers.blur) return;
        const int blur = Read<int>(layers.blur, 0xC), bg = Read<int>(layers.background, 0xC);
        if (blur != blurIndex || bg != bgIndex)
        {
            blurIndex = blur;
            bgIndex = bg;
            last = {};
            failed = false;
        }
        if (failed) return;
        const State a = ReadState(layers.blur), b = ReadState(layers.background);
        if ((!Lion::Same(a, {}) && !Lion::Same(a, last)) ||
            (!Lion::Same(b, {}) && !Lion::Same(b, last))) return;
        if (Lion::Same(a, desired) && Lion::Same(b, desired)) return;

        auto type = WidgetClass(layers.blur);
        if (!type || type != WidgetClass(layers.background)) return;
        auto scale = Setter(type, "SetRenderScale", sizeof(Lion::Scale), 0x31B90D0);
        auto clip = Setter(type, "SetClipping", sizeof(BYTE), 0x31B3370);
        if (!scale || !clip)
        {
            failed = true;
            Log("Training pause background left alone because the widget setters did not match.");
            return;
        }
        auto apply = [&](bool blurLayer, State value) {
            auto layer = blurLayer ? layers.blur : layers.background;
            auto dispatch = reinterpret_cast<ProcessEvent>(g_base + 0x13C0A50);
            auto args = value;
            dispatch(layer, scale, &args.scale);
            dispatch(layer, clip, &args.clip);
            return Lion::Same(ReadState(layer), value);
        };
        const auto result = Lion::SetBackdrops(a, b, desired, apply);
        if (result != Lion::Result::Applied)
        {
            failed = true;
            Log("Training pause layout was rejected. Restoring both layers %s.",
                result == Lion::Result::Restored ? "succeeded" : "failed");
            return;
        }
        last = desired;
        Log("Training pause blur and backdrop scale %.4fx%.4f to %.4fx%.4f, clipping %u to %u.",
            a.scale.x, a.scale.y, desired.scale.x, desired.scale.y, unsigned(a.clip), unsigned(desired.clip));
    }
}
