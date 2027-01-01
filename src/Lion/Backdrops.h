#pragma once
#include "SelectionLayout.h"
#include "Objects.h"

// The primary layout clips every menu to 16:9, backgrounds included. Follow it
// to the screens on show and let only their backgrounds paint past that clip.
namespace Backdrops
{
    using namespace LionUI;
    using Lion::Fill;
    using State = Lion::Backdrop;

    struct Layer { const char* type; const char* name; Fill fill; };
    struct Screen { const char* type; const char* title; Layer layers[3]; };

    constexpr Screen screens[] = {
        { "WBP_EpilepsyWarning_C", "Epilepsy warning", { { "Image", "BGFill", Fill::Cover } } },
        { "WBP_Disconnected_Splash_C", "Connection notice", { { "Image", "Background", Fill::Cover } } },
        { "WBP_TitleSplash_C", "Title", { { "Image", "TitleSplash", Fill::Middle } } },
        { "WBP_GameplayMenuSubmenuLayout_C", "Pause menu", {
            { "BackgroundBlur", nullptr, Fill::Stretch }, { "Border", "BG", Fill::Stretch } } },
        { "WBP_GameplayMenuConfirmationMenu_C", "Confirmation prompt", { { "Image", "BackgroundImage", Fill::Stretch } } },
        { "WBP_GameplayMenuOptionModal_C", "Option prompt", { { "Image", "BGFill", Fill::Stretch } } },
        { "WBP_VersusPostGame_C", "Versus results", {
            { "WBP_BackgroundTheme_C", "WBP_BackgroundTheme", Fill::Cover }, { "Image", "Gradient", Fill::Bottom } } },
        { "WBP_EndOfGameUIVisuals_C", "Match results", { { "WBP_BackgroundTheme_C", "WBP_BackgroundTheme", Fill::Cover } } },
        { "WBP_SurvivalDefeat_C", "The Climb game over", {
            { "Image", "BGOverlay", Fill::Stretch }, { "Image", "FractalBanner", Fill::Across } } },
        { "WBP_SurvivalNodeMapScreen_C", "The Climb map", {
            { "WBP_SurvivalScreenBackground_C", "WBP_SurvivalScreenBackground", Fill::Cover },
            { "WBP_MapVignette_C", "WBP_MapVignette", Fill::Stretch },
            { "WBP_SurvivalNodeMap_C", "WBP_SurvivalNodeMap", Fill::Taller } } },
        { "WBP_SurvivalChooseAugmentScreen_C", "The Climb augments", { { "Image", "Background", Fill::Stretch } } },
        { "WBP_PlayScreenContent_Survival_C", "The Climb difficulty menu", { { "Image", "BG", Fill::Enlarge } } },
        { "WBP_ChampRosterLanding_C", "Champions", { { "WBP_ChampRosterBackground_C", "WBP_ChampRosterBackground", Fill::Cover } } },
        { "MainMenuSettings_C", "Settings", { { "WBP_BackgroundTheme_C", "WBP_BackgroundTheme", Fill::Cover } } },
        { "WBP_SurvivalVictory_C", "The Climb victory", { { "Image", "Background", Fill::Stretch } } },
    };

    // Widgets that only hold other screens.
    constexpr const char* holders[] = {
        "WBP_PrimaryLayout_C", "WBP_MajorModesUILayer_C", "WBP_GameSubUILayer_C", "WBP_MenuStackUILayer_C",
        "WBP_OverlayUILayer_C", "WBP_UpperOverlayUILayer_C", "WBP_ModalUILayer_C",
        "WBP_TrainingModeLayout_C", "WBP_VersusModeLayout_C", "WBP_SurvivalModeLayout_C",
        "WBP_GameplayMenusOverlay_C", "WBP_GameplayMenuNav_C", "WBP_SurvivalGameplayMenuNav_C",
        "WBP_SurvivalResults_C", "WBP_MenuUILayer_C", "WBP_MenusLayer_C", "WBP_SurvivalModeTopLevelPlayMenu_C",
        "WBP_ChampionsMenu_C", "WBP_New_OptionsMenu_C", "WBP_TitleScreen_C",
    };

    // One background on one screen, for as long as the game keeps it. Menus are
    // reused, so a closed one still has to be put back after a resize.
    struct Seen { int index; DWORD number; State last; bool failed; Lion::Enlarged enlarged; Lion::Scroll stock, scroll; };
    static Seen seen[32];
    static int used;
    static bool widened;

    static Seen& Remember(BYTE* layer)
    {
        const int index = Read<int>(layer, 0xC);
        const DWORD number = Read<DWORD>(layer, 0x1C);
        for (auto& one : seen)
        {
            if (one.index == index && one.number == number) return one;
        }
        auto& one = seen[used++ % _countof(seen)];
        one = { index, number };
        return one;
    }

    static BYTE* Root(BYTE* widget)
    {
        return Ref(Ref(widget, 0x278), 0x30);
    }

    static BYTE* WidgetClass(BYTE* layer)
    {
        auto type = Ref(layer, 0x10);
        for (int i = 0; type && i < 12 && !Named(type, "Widget"); ++i) type = Ref(type, 0x40);
        return Named(type, "Widget") && Ref(Ref(layer, 0), 0x268) == g_base + 0x13C0A50 &&
            Lion::Same(Read<Lion::Scale>(layer, 0xC8), {0.5, 0.5}) ? type : nullptr;
    }

    static State ReadState(BYTE* layer)
    {
        return { Read<Lion::Scale>(layer, 0xA0), Read<BYTE>(layer, 0xDB) };
    }

    // An opening animation writes the artwork's scale after the fix has run, so
    // make the layer itself bigger and leave the scale to the game. The Climb's
    // route gets room for its lines the same way.
    static void EnlargeLayer(BYTE* layer, BYTE* slot, const Screen& screen, const Layer& wanted, Lion::Scale window)
    {
        using Lion::Enlarged;
        const bool art = wanted.fill == Fill::Enlarge;
        const auto size = art ? Lion::Enlarge : Lion::Taller;
        const auto read = [&] {
            return Enlarged{ Read<Lion::Padding>(slot, 0x40), art ? Read<Lion::Picture>(layer, 0x198) : Lion::Picture{},
                Read<BYTE>(layer, 0xDB) };
        };
        auto& mine = Remember(layer);
        const Enlarged desired = size(window), before = read();
        if (mine.failed || Lion::Same(before, desired) ||
            (!Lion::Same(before, size({})) && !Lion::Same(before, mine.enlarged))) return;

        auto type = WidgetClass(layer);
        auto clip = type ? Setter(type, "SetClipping", sizeof(BYTE), 0x31B3370) : nullptr;
        auto margin = Ref(Ref(slot, 0), 0x268) == g_base + 0x13C0A50 ?
            Setter(Ref(slot, 0x10), "SetPadding", sizeof(Lion::Padding), 0x31B8A00) : nullptr;
        if (!clip || !margin)
        {
            mine.failed = true;
            Log("%s: %s left alone because its setters did not match.", screen.title, wanted.name);
            return;
        }
        const auto apply = [&](Enlarged value) {
            auto dispatch = reinterpret_cast<ProcessEvent>(g_base + 0x13C0A50);
            if (art) *reinterpret_cast<Lion::Picture*>(layer + 0x198) = value.picture;
            dispatch(slot, margin, &value.margin);
            dispatch(layer, clip, &value.clip);
            return Lion::Same(read(), value);
        };
        if (!apply(desired))
        {
            mine.failed = true;
            Log("%s: %s was rejected. Putting it back %s.", screen.title, wanted.name, apply(before) ? "succeeded" : "failed");
            return;
        }
        mine.enlarged = desired;
        Log("%s: %s side margins %.0f to %.0f, top and bottom %.0f to %.0f, clipping %u to %u.", screen.title, wanted.name,
            before.margin.left, desired.margin.left, before.margin.top, desired.margin.top,
            unsigned(before.clip), unsigned(desired.clip));
    }

    // The list inside the route would take its edges, its shadows and the rows it
    // scrolls to along with the extra room. Hold it in place and only let it show.
    static void HoldScroll(BYTE* route, BYTE* outer, const Screen& screen)
    {
        using Lion::Scroll;
        constexpr DWORD Top = 0x1B1, Bottom = 0x281; // FSlateBrush::DrawAs in the list's style
        auto list = Selection::Child(Root(route), "ScrollBox", "OverlaySlot", "ScrollBox");
        auto slot = Slot(list, "ScrollBox", "OverlaySlot");
        if (!slot || Read<WORD>(slot, 0x50) != 0) return;
        const auto read = [&] {
            return Scroll{ Read<Lion::Padding>(slot, 0x40), Read<BYTE>(list, 0xDB), Read<BYTE>(list, Top), Read<BYTE>(list, Bottom) };
        };
        auto& mine = Remember(list);
        if (mine.failed) return;
        const Scroll before = read();
        if (!mine.stock.top)
        {
            if (!Lion::Same(before.margin, {}) || before.clip > 1 || before.top - 1u > 3 || before.bottom - 1u > 3) return;
            mine.stock = mine.scroll = before;
        }
        const Scroll desired = Lion::KeepScroll(mine.stock, -Read<Lion::Padding>(outer, 0x40).top);
        if (Lion::Same(before, desired) || !Lion::Same(before, mine.scroll)) return;

        auto type = WidgetClass(list);
        auto clip = type ? Setter(type, "SetClipping", sizeof(BYTE), 0x31B3370) : nullptr;
        auto margin = Ref(Ref(slot, 0), 0x268) == g_base + 0x13C0A50 ?
            Setter(Ref(slot, 0x10), "SetPadding", sizeof(Lion::Padding), 0x31B8A00) : nullptr;
        if (!clip || !margin)
        {
            mine.failed = true;
            Log("%s: the list was left alone because its setters did not match.", screen.title);
            return;
        }
        const auto apply = [&](Scroll value) {
            auto dispatch = reinterpret_cast<ProcessEvent>(g_base + 0x13C0A50);
            list[Top] = value.top;
            list[Bottom] = value.bottom;
            dispatch(slot, margin, &value.margin);
            dispatch(list, clip, &value.clip);
            return Lion::Same(read(), value);
        };
        if (!apply(desired))
        {
            mine.failed = true;
            Log("%s: the list was rejected. Putting it back %s.", screen.title, apply(before) ? "succeeded" : "failed");
            return;
        }
        mine.scroll = desired;
        Log("%s: list margins %.0f to %.0f, clipping %u to %u, scroll shadows %u and %u to %u and %u.", screen.title,
            before.margin.top, desired.margin.top, unsigned(before.clip), unsigned(desired.clip), unsigned(before.top),
            unsigned(before.bottom), unsigned(desired.top), unsigned(desired.bottom));
    }

    static void FitLayer(BYTE* root, const Screen& screen, const Layer& wanted, Lion::Scale window)
    {
        if (!wanted.type || !Is(root, "Overlay")) return;
        auto layer = Selection::Child(root, wanted.type, "OverlaySlot", wanted.name);
        auto slot = Slot(layer, wanted.type, "OverlaySlot");
        // Down in the high byte, across in the low one: 0 fills, 2 is the middle, 3 the bottom.
        const WORD place = wanted.fill == Fill::Bottom ? 0x300 : wanted.fill == Fill::Across ? 0x200 :
            wanted.fill == Fill::Middle ? 0x202 : 0;
        if (!slot || Read<WORD>(slot, 0x50) != place) return;
        if (wanted.fill == Fill::Enlarge || wanted.fill == Fill::Taller)
        {
            EnlargeLayer(layer, slot, screen, wanted, window);
            if (wanted.fill == Fill::Taller) HoldScroll(layer, slot, screen);
            return;
        }
        if (!Lion::Same(Read<Lion::Padding>(slot, 0x40), {})) return;
        auto& mine = Remember(layer);
        if (mine.failed) return;
        // The gradient is as tall as its picture.
        const double height = wanted.fill == Fill::Bottom ? Read<float>(layer, 0x19C) : 0;
        const State desired = Lion::FillWindow(window, wanted.fill, height), before = ReadState(layer);
        if (Lion::Same(before, desired) || (!Lion::Same(before, {}) && !Lion::Same(before, mine.last))) return;

        auto type = WidgetClass(layer);
        auto scale = type ? Setter(type, "SetRenderScale", sizeof(Lion::Scale), 0x31B90D0) : nullptr;
        auto clip = type ? Setter(type, "SetClipping", sizeof(BYTE), 0x31B3370) : nullptr;
        if (!scale || !clip)
        {
            mine.failed = true;
            Log("%s: %s left alone because its setters did not match.", screen.title, wanted.type);
            return;
        }
        const auto result = Lion::SetBackdrop(before, desired, [&](State value) {
            auto dispatch = reinterpret_cast<ProcessEvent>(g_base + 0x13C0A50);
            dispatch(layer, scale, &value.scale);
            dispatch(layer, clip, &value.clip);
            return Lion::Same(ReadState(layer), value);
        });
        if (result != Lion::Result::Applied)
        {
            mine.failed = true;
            Log("%s: %s was rejected. Putting it back %s.", screen.title, wanted.type,
                result == Lion::Result::Restored ? "succeeded" : "failed");
            return;
        }
        mine.last = desired;
        Log("%s: %s scale %.4fx%.4f to %.4fx%.4f, clipping %u to %u.", screen.title, wanted.name ? wanted.name : wanted.type,
            before.scale.x, before.scale.y, desired.scale.x, desired.scale.y, unsigned(before.clip), unsigned(desired.clip));
    }

    // The notice's heading wraps to a box as wide as itself, so the layout pass
    // that follows a background change breaks it in two. Keep it on one line.
    static void KeepHeading(BYTE* root, const Screen& screen)
    {
        static int failed = -1;
        auto text = Selection::Child(Selection::Child(root, "VerticalBox", "OverlaySlot"), "LionCommonTextBlock",
            "VerticalBoxSlot", "ModalHeader");
        if (!text || !(Read<BYTE>(text, 0x17D) & 1) || Read<int>(text, 0xC) == failed) return;
        auto type = WidgetClass(text) ? Ref(text, 0x10) : nullptr;
        for (int i = 0; type && i < 12 && !Named(type, "TextBlock"); ++i) type = Ref(type, 0x40);
        auto wrap = Named(type, "TextBlock") ? Setter(type, "SetAutoWrapText", sizeof(bool), 0x31B27C0) : nullptr;
        bool on = false;
        if (wrap) reinterpret_cast<ProcessEvent>(g_base + 0x13C0A50)(text, wrap, &on);
        if (Read<BYTE>(text, 0x17D) & 1)
        {
            failed = Read<int>(text, 0xC);
            Log("%s: the heading may wrap because its setter %s.", screen.title, wrap ? "was rejected" : "did not match");
            return;
        }
        Log("%s: heading kept on one line, wrapping 1 to 0.", screen.title);
    }

    static void Report(BYTE* widget)
    {
        static DWORD known[128];
        static int count;
        const DWORD name = Read<DWORD>(Ref(widget, 0x10), 0x18);
        for (int i = 0; i < count; ++i)
        {
            if (known[i] == name) return;
        }
        if (count == _countof(known)) return;
        known[count++] = name;
        const char* text;
        const int length = NameText(name, text);
        if (length > 4 && !memcmp(text, "WBP_", 4)) Log("Screen %.*s has no background to extend.", length, text);
    }

    static void Visit(BYTE* widget, Lion::Scale window, int depth)
    {
        if (!Live(widget) || depth > 16) return;
        const BYTE visibility = Read<BYTE>(widget, 0xDC);
        if (visibility == 1 || visibility == 2) return; // collapsed or hidden
        if (Is(widget, "Overlay") || Is(widget, "SizeBox"))
        {
            const auto children = Read<Selection::List>(widget, 0x178);
            if (!children.valid(64)) return;
            for (int i = 0; i < children.count; ++i) Visit(Ref(children.data[i], 0x30), window, depth + 1);
            return;
        }
        if (Is(widget, "WidgetSwitcher") || Is(widget, "CommonActivatableWidgetSwitcher"))
        {
            const auto pages = Read<Selection::List>(widget, 0x178);
            const int page = Read<int>(widget, 0x190);
            if (pages.valid(64) && page >= 0 && page < pages.count) Visit(Ref(pages.data[page], 0x30), window, depth + 1);
            return;
        }
        if (Is(widget, "CommonActivatableWidgetStack")) return Visit(Ref(widget, 0x1B0), window, depth + 1);
        for (const auto& screen : screens)
        {
            if (!Is(widget, screen.type)) continue;
            for (const auto& layer : screen.layers) FitLayer(Root(widget), screen, layer, window);
            if (Is(widget, "WBP_Disconnected_Splash_C")) KeepHeading(Root(widget), screen);
            return;
        }
        for (auto holder : holders)
        {
            if (Is(widget, holder)) return Visit(Root(widget), window, depth + 1);
        }
        Report(widget);
    }

    static void Fit(BYTE*, NativeDisplay::Frame& frame)
    {
        Lion::Scale window;
        if (!enabled || !Lion::BackdropScale(frame.client, window)) return;
        const bool wide = !Lion::Same(window, {});
        // Keep looking at 16:9 too once something was changed.
        if (!wide && !widened) return;
        widened = true;
        __try { Visit(Objects::PrimaryLayout(), window, 0); }
        __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            // A screen was taken down while it was being read.
        }
    }
}
