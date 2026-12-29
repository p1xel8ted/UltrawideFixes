#pragma once
#include "SelectionLayout.h"

namespace SelectionArt
{
    using namespace LionUI;
    using Selection::Child;

    static BYTE* Root(BYTE* widget)
    {
        auto root = Ref(Ref(widget, 0x278), 0x30);
        return Is(root, "Overlay") ? root : nullptr;
    }

    struct Pictures
    {
        BYTE* champions[4]{};
        BYTE* votes[4]{};
        BYTE* stage{};
        BYTE* title{};
    };

    static BYTE* Preview(BYTE* root)
    {
        auto size = Child(root, "SizeBox", "OverlaySlot");
        auto panel = Child(size, "Overlay", "SizeBoxSlot");
        return Child(panel, "Image", "OverlaySlot", "StagePreview");
    }

    static Pictures Find(BYTE* box)
    {
        Pictures result{};
        auto contents = Child(box, "Overlay", "SizeBoxSlot");
        auto phases = Child(contents, "CommonActivatableWidgetSwitcher", "OverlaySlot", "PhaseSwitcher");
        auto champions = Child(phases, "WBP_PregameChampionSelectBackground_C", "WidgetSwitcherSlot");
        auto scale = Child(Root(champions), "ScaleBox", "OverlaySlot");
        auto overlay = Child(scale, "Overlay", "ScaleBoxSlot");
        auto portraits = Child(overlay, "Overlay", "OverlaySlot", "ChampPortraits");
        auto teams = Child(portraits, "HorizontalBox", "OverlaySlot");
        for (int side = 0; side < 2; ++side)
        {
            auto team = Child(teams, "HorizontalBox", "HorizontalBoxSlot", side ? "TeamRight" : "TeamLeft");
            const char* names[] = { side ? "PointSlot_Right" : "PointSlot_Left",
                                    side ? "AssistSlot_Right" : "AssistSlot_Left" };
            for (int role = 0; role < 2; ++role)
            {
                auto slot = Child(team, "PregameSlotUI_C", "HorizontalBoxSlot", names[role]);
                result.champions[2 * side + role] = Child(Root(slot), "Image", "OverlaySlot", "View");
            }
        }

        auto stages = Root(Child(phases, "WBP_StageSelectBackground_C", "WidgetSwitcherSlot"));
        auto view = Root(Child(stages, "WBP_StageSelect_View_C", "OverlaySlot", "WBP_StageSelect_View"));
        result.stage = Preview(view);
        result.title = Child(view, "LionCommonTextBlock", "OverlaySlot", "StageNameBig");
        auto votes = Child(Child(stages, "Overlay", "OverlaySlot"), "HorizontalBox", "OverlaySlot", "HorizontalBox");
        for (int side = 0; side < 2; ++side)
        {
            auto team = Child(votes, "HorizontalBox", "HorizontalBoxSlot", side ? "TeamRight" : "TeamLeft");
            const char* names[] = { side ? "WBP_StageSelect_View_RightPoint" : "WBP_StageSelect_View_LeftPoint",
                                    side ? "WBP_StageSelect_View_RightAssist" : "WBP_StageSelect_View_LeftAssist" };
            for (int role = 0; role < 2; ++role)
            {
                auto slot = Child(team, "WBP_StageSelect_View_C", "HorizontalBoxSlot", names[role]);
                result.votes[2 * side + role] = Preview(Root(slot));
            }
        }
        return result;
    }

    static bool FitTitle(BYTE* title, int height)
    {
        auto slot = Slot(title, "LionCommonTextBlock", "OverlaySlot");
        if (!slot || Ref(Ref(slot, 0), 0x268) != g_base + 0x13C0A50) return false;
        static thread_local int owner;
        static thread_local Lion::Padding last{};
        const int index = Read<int>(slot, 0xC);
        const auto current = Read<Lion::Padding>(slot, 0x40);
        constexpr Lion::Padding original{50, 50, 50, 10};
        if (!Lion::Same(current, original) && (index != owner || !Lion::Same(current, last))) return false;
        auto desired = original;
        desired.top += Lion::ControlPadding(height).top;
        if (Lion::Same(current, desired)) return true;
        auto setter = Setter(Ref(slot, 0x10), "SetPadding", sizeof(desired), 0x31B8A00);
        if (!setter) return false;
        reinterpret_cast<ProcessEvent>(g_base + 0x13C0A50)(slot, setter, &desired);
        if (!Lion::Same(Read<Lion::Padding>(slot, 0x40), desired)) return false;
        owner = index;
        last = desired;
        Log("Stage name top margin %.1f", desired.top);
        return true;
    }

    struct Parameter { DWORD name, number; float value; };
    static_assert(sizeof(Parameter) == 12);

    struct State
    {
        int index{}, height{};
        Lion::ArtScale scale{};
    };

    struct Change
    {
        BYTE* material{};
        BYTE* setter{};
        Parameter args{};
        State next{};
    };

    // The voting panels inherit ScalePortrait from M_UI_StageSelect_View
    // until the game animates it. Resolve the loaded name once per session.
    static DWORD StageScaleName()
    {
        static thread_local DWORD id{};
        static thread_local ULONGLONG retry{};
        if (id || GetTickCount64() < retry) return id;
        retry = GetTickCount64() + 5000;
        auto pool = g_base + 0xAFA0800;
        const DWORD last = Read<DWORD>(pool, 8);
        const DWORD cursor = Read<DWORD>(pool, 12);
        if (last >= 8192 || cursor > 0x20000) return 0;
        constexpr char name[] = "ScalePortrait";
        for (DWORD block = 0; block <= last; ++block)
        {
            auto data = Ref(pool, 0x10 + block * 8);
            if (!data) continue;
            const DWORD end = block == last ? cursor : 0x20000;
            for (DWORD pos = 0; pos + 2 <= end;)
            {
                const WORD header = Read<WORD>(data, pos);
                const DWORD length = header >> 6;
                const DWORD bytes = length << (header & 1);
                if (!length || pos + 2 + bytes > end) break;
                if (!(header & 1) && length == sizeof(name) - 1 && !memcmp(data + pos + 2, name, length))
                {
                    id = (block << 16) | (pos >> 1);
                    return id;
                }
                pos += 2 + ((bytes + 1) & ~1u);
            }
        }
        static thread_local bool reported{};
        if (!reported) Log("Stage preview scale name unavailable.");
        reported = true;
        return 0;
    }

    enum class Picture { Champion, Vote, Reveal };

    // Only change the brush's dynamic instance, leaving the shared asset alone.
    static Change Prepare(BYTE* image, Picture kind, int height, const State& state)
    {
        if (height == 1080 && state.height <= 1080) return {};
        auto material = Ref(image, 0x180 + 0x90);
        if (!Is(material, "MaterialInstanceDynamic")) return {};
        auto source = Ref(material, 0x110);
        const char* parent = kind == Picture::Champion ? "MI_UI_ChampSelect_View" :
            kind == Picture::Vote ? "MI_UI_StageSelect_Vote" : "MI_UI_StageSelect_Result";
        if (!Is(source, "MaterialInstanceConstant") || !Named(source, parent)) return {};
        const auto scalars = Read<Selection::List>(material, 0x168);
        if (scalars.count ? !scalars.valid(128) : (scalars.capacity < 0 || scalars.capacity > 128)) return {};
        const bool stage = kind != Picture::Champion;
        DWORD name{};
        float value{};
        for (int i = 0; i < scalars.count; ++i)
        {
            // FScalarParameterValue (UE 5.4), unnumbered FName and global index.
            auto entry = reinterpret_cast<BYTE*>(scalars.data) + i * 0x24;
            const DWORD key = Read<DWORD>(entry, 0);
            if (!NameEquals(key, stage ? "ScalePortrait" : "Portrait Scale") ||
                Read<DWORD>(entry, 4) || Read<BYTE>(entry, 8) != 2 || Read<int>(entry, 12) != -1) continue;
            name = key;
            value = Read<float>(entry, 16);
            break;
        }
        if (!name)
        {
            if (kind != Picture::Vote || height == 1080) return { material };
            name = StageScaleName();
            if (!name || !NameEquals(name, "ScalePortrait")) return {};
            value = 2.0f;
        }
        const int index = Read<int>(material, 0xC);
        const auto previous = state.index == index ? state.scale : Lion::ArtScale{};
        const auto next = previous.fit(value, height, stage);
        if (!next.applied || next.applied == value) return { material };
        auto setter = Setter(Ref(material, 0x10), "SetScalarParameterValue", sizeof(Parameter), 0x3A1D180, 2);
        if (!setter || Ref(Ref(material, 0), 0x268) != g_base + 0x13C0A50) return {};
        return { material, setter, { name, 0, next.applied }, { index, height, next } };
    }

    static bool Fit(BYTE* box, int height)
    {
        static thread_local State states[9];
        static thread_local int owner;
        static thread_local bool titleAdjusted;
        const int index = Read<int>(box, 0xC);
        if (index != owner)
        {
            for (auto& state : states) state = {};
            owner = index;
            titleAdjusted = false;
        }
        Change changes[9]{};
        BYTE* title{};
        __try
        {
            auto pictures = Find(box);
            title = pictures.title;
            for (int i = 0; i < 4; ++i)
            {
                changes[i] = Prepare(pictures.champions[i], Picture::Champion, height, states[i]);
                changes[i + 4] = Prepare(pictures.votes[i], Picture::Vote, height, states[i + 4]);
            }
            changes[8] = Prepare(pictures.stage, Picture::Reveal, height, states[8]);
        }
        __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            // The pregame widget tree is being removed.
            return false;
        }
        bool complete = true;
        for (int i = 0; i < 9; ++i)
        {
            auto& change = changes[i];
            if (!change.setter)
            {
                // If the game already reset the parameter, release it. Retry
                // only while an adjusted instance is unavailable for restore.
                if (height == 1080 && states[i].height > 1080)
                {
                    if (change.material) states[i] = {};
                    else complete = false;
                }
                continue;
            }
            reinterpret_cast<ProcessEvent>(g_base + 0x13C0A50)(change.material, change.setter, &change.args);
            if (states[i].height != height)
                Log("Selection %s artwork at height %d, scale %.5f to %.5f",
                    i < 4 ? "champion" : i < 8 ? "stage preview" : "stage reveal",
                    height, change.next.scale.original, change.next.scale.applied);
            states[i] = change.next;
        }
        if (title && FitTitle(title, height)) titleAdjusted = height != 1080;
        return complete && (height != 1080 || !titleAdjusted);
    }
}
