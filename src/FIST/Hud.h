#pragma once
#include <cmath>

namespace Hud
{
    static Target worldRef = { "current Unreal world",
        "48 8B 05 ? ? ? ? 48 85 C0 74 ? 48 8B C8 E8 ? ? ? ? FF C8 83 F8 01 0F 96 C0 48 83 C4 20 5B C3" };
    static Target modeRef = { "ZingangBlueprintFunctionLibrary.GetGameMode",
        "40 53 48 83 EC 20 E8 ? ? ? ? 48 8B D8 48 85 C0 74 ? E8 ? ? ? ? 48 8B 4B 10 48 83 C0 30 "
        "48 63 50 08 3B 51 38 7F ? 48 8B 49 30 48 39 04 D1 75 ? 48 8B C3 48 83 C4 20 5B C3 33 C0 "
        "48 83 C4 20 5B C3 CC CC CC CC CC CC CC CC CC CC CC CC 48 89 5C 24 08 48 89 54 24 10 57 48 83 EC 20" };
    static Target hudRef = { "game HUD on item pickup",
        "48 8B 98 18 01 00 00 48 85 DB 74 ? E8 ? ? ? ? 48 8B 53 10 4C 8D 40 30 48 63 40 38 "
        "3B 42 38 7F ? 48 8B C8 48 8B 42 30 4C 39 04 C8 75 ? 85 FF 7E ? 85 F6 7F ? 48 8B 8B 08 03 00 00 "
        "48 85 C9 74 ? 41 B0 01 EB ? 85 FF 79 ? 85 F6 7E ? 48 8B 8B 08 03 00 00" };
    static Target namesRef = { "Unreal name pool",
        "48 8D 15 ? ? ? ? EB ? 48 8D 0D ? ? ? ? E8 ? ? ? ? 48 8B D0 C6 05 ? ? ? ? 01 48 8B 44 24 30 "
        "33 ED 48 C1 E8 20 8B CF 8D 3C 00 8B 46 04 48 03 7C CA 10 0F B7 17 C1 EA 06" };
    static Target objectsRef = { "live Unreal objects",
        "8B 40 0C 3B 05 ? ? ? ? 7D ? 99 0F B7 D2 03 C2 8B C8 0F B7 C0 2B C2 4C 63 C0 48 8B 05 ? ? ? ? "
        "C1 F9 10 48 63 C9 48 8B 14 C8 4B 8D 0C 40 4C 8D 04 CA EB ? 4C 8B C6 41 8B 40 08 0F BA E0 1E" };
    static Target treeRef = { "UMG widget tree and root",
        "48 8B 89 D8 01 00 00 48 85 C9 74 ? 48 8B 49 28 48 85 C9 74 ? 48 8B 01 48 FF A0 68 02 00 00 C3" };
    static Target childAt = { "UMG panel child",
        "85 D2 78 ? 3B 91 10 01 00 00 7D ? 48 8B 81 08 01 00 00 48 63 D2 48 8B 04 D0 48 85 C0 74 ? 48 8B 40 30 C3 33 C0 C3" };
    static Target inViewport = { "UMG viewport membership",
        "48 83 B9 38 02 00 00 00 74 ? 48 8B 81 40 02 00 00 48 85 C0 74 ? 83 78 08 00 7E ? B0 01 C3 32 C0 C3" };
    static Target scale = { "UMG viewport scale",
        "40 53 48 83 EC 30 65 48 8B 04 25 58 00 00 00 48 8B D9 8B 15 ? ? ? ? B9 ? ? ? ? 48 8B 14 D0 "
        "8B 04 11 39 05 ? ? ? ? 0F 8F ? ? ? ? 80 3D ? ? ? ? 00 74 ? 48 8B 05 ? ? ? ? 48 39 05 ? ? ? ? 75 ? F3 0F 10 05 ? ? ? ?" };
    static Target translate = { "UMG render translation",
        "48 89 91 90 00 00 00 E9 ? ? ? ? CC CC CC CC 89 91 24 01 00 00 44 89 81 28 01 00 00" };

    static BYTE** world;
    static BYTE*** chunks;
    static int* count;
    static BYTE* names;
    static bool widgetsReady, hudReady;

    static bool Readable(const void* data, size_t size)
    {
        MEMORY_BASIC_INFORMATION page{};
        return data && size && VirtualQuery(data, &page, sizeof(page)) && page.State == MEM_COMMIT &&
            !(page.Protect & (PAGE_NOACCESS | PAGE_GUARD)) && page.Protect != PAGE_EXECUTE &&
            size <= page.RegionSize - (ULONG_PTR(data) - ULONG_PTR(page.BaseAddress));
    }

    // Resolve indices on the game thread. A collected widget can be replaced in the same slot.
    static BYTE* Resolve(int index)
    {
        if (!count || !chunks || !*chunks || index < 0 || index >= *count) return nullptr;
        BYTE* block = (*chunks)[index >> 16];
        if (!block) return nullptr;
        BYTE* item = block + 24 * (index & 65535);
        if (*reinterpret_cast<unsigned*>(item + 8) & 0x30000000U) return nullptr;
        BYTE* obj = *reinterpret_cast<BYTE**>(item);
        if (!obj || *reinterpret_cast<int*>(obj + 12) != index ||
            (*reinterpret_cast<unsigned*>(obj + 8) & 0x18010U)) return nullptr;
        return obj;
    }

    static int Index(const BYTE* obj)
    {
        if (ULONG_PTR(obj) % alignof(void*) || !Readable(obj, 0x28)) return -1;
        const int index = *reinterpret_cast<const int*>(obj + 12);
        return Resolve(index) == obj ? index : -1;
    }

    static bool Live(const BYTE* obj) { return Index(obj) >= 0; }

    // The numeric suffix is stored separately. Compare the base name only.
    static bool Named(const BYTE* obj, const char* text)
    {
        if (!names || !Live(obj)) return false;
        const unsigned id = *reinterpret_cast<const unsigned*>(obj + 0x18);
        if ((id >> 16) >= 8192) return false;
        const BYTE* block = reinterpret_cast<BYTE**>(names + 16)[id >> 16];
        if (!block) return false;
        const BYTE* entry = block + 2 * (id & 65535);
        const unsigned header = *reinterpret_cast<const unsigned short*>(entry);
        return !(header & 1) && (header >> 6) == strlen(text) &&
            !_strnicmp(reinterpret_cast<const char*>(entry + 2), text, header >> 6);
    }

    static bool Is(const BYTE* obj, const char* type)
    {
        return Live(obj) && Named(*reinterpret_cast<BYTE* const*>(obj + 16), type);
    }

    static BYTE* World()
    {
        return world && Is(*world, "World") ? *world : nullptr;
    }

    static BYTE* GameMode()
    {
        BYTE* w = World();
        if (!w || !Found(modeRef)) return nullptr;
        BYTE* mode = reinterpret_cast<BYTE*(*)(BYTE*)>(modeRef.at)(w);
        return Live(mode) ? mode : nullptr;
    }

    static bool Ready() { return widgetsReady; }
    static unsigned generation;

    static BYTE* Root(BYTE* user)
    {
        if (!Ready() || !Live(user) || !Readable(user, 0x1e0)) return nullptr;
        BYTE* tree = *reinterpret_cast<BYTE**>(user + 0x1d8);
        if (!Is(tree, "WidgetTree") || !Readable(tree, 0x30)) return nullptr;
        BYTE* root = *reinterpret_cast<BYTE**>(tree + 0x28);
        return Live(root) ? root : nullptr;
    }

    static BYTE* Child(BYTE* panel, int index)
    {
        if (!Ready() || !Live(panel) || !Readable(panel, 0x118)) return nullptr;
        BYTE* child = reinterpret_cast<BYTE*(*)(BYTE*, int)>(childAt.at)(panel, index);
        return Live(child) ? child : nullptr;
    }

    static bool InViewport(BYTE* user)
    {
        return Ready() && Live(user) && Readable(user, 0x248) &&
            reinterpret_cast<bool(*)(BYTE*)>(inViewport.at)(user);
    }

    static float ViewportScale(BYTE* context)
    {
        if (!Ready() || !Live(context)) return 0;
        const float s = reinterpret_cast<float(*)(BYTE*)>(scale.at)(context);
        return s > 0 && std::isfinite(s) ? s : 0;
    }

    struct Shift
    {
        BYTE* owner = nullptr;
        int index = -1;
        float original = 0, last = 0;

        void Apply(BYTE* widget, float dx)
        {
            const int current = Index(widget);
            if (!Ready() || current < 0 || !Readable(widget, 0x98) || !std::isfinite(dx)) return;
            struct Translation { float x, y; };
            Translation value;
            memcpy(&value, widget + 0x90, sizeof(value));
            if (!std::isfinite(value.x) || !std::isfinite(value.y)) return;
            if (owner != widget || index != current || value.x != last)
            {
                original = value.x;
                owner = widget;
                index = current;
            }
            last = original + dx;
            if (value.x == last) return;
            value.x = last;
            reinterpret_cast<void(*)(BYTE*, Translation)>(translate.at)(widget, value);
        }
    };

    static void Install()
    {
        world = reinterpret_cast<BYTE**>(AddressIn(worldRef, 3, sizeof(void*)));
        names = AddressIn(namesRef, 3, 16 + 8192 * sizeof(void*));
        count = reinterpret_cast<int*>(AddressIn(objectsRef, 5, sizeof(int)));
        chunks = reinterpret_cast<BYTE***>(AddressIn(objectsRef, 30, sizeof(void*)));
        widgetsReady = InstallFeature("UMG layout", {
            Require("live object index", chunks && count && reinterpret_cast<BYTE*>(count) == reinterpret_cast<BYTE*>(chunks) + 20),
            Require("name pool", names && names == AddressIn(namesRef, 12, 16)),
            Require(treeRef), Require(childAt), Require(inViewport), Require(translate), Require(scale)
        });
        hudReady = InstallFeature("Gameplay HUD", {
            Require("UMG layout", Ready()), Require("world", world != nullptr), Require(modeRef), Require(hudRef)
        });
    }

    static void Update(int width, int height, int targetWidth, NativeDisplay::Frame& frame)
    {
        if (!hudReady || width < 1 || height < 1 || targetWidth < 1 || targetWidth > width) return;
        BYTE* mode = GameMode();
        BYTE* hud = mode && Readable(mode, 0x310) ? *reinterpret_cast<BYTE**>(mode + 0x308) : nullptr;
        static thread_local int active = -2;
        if (!Is(hud, "UMG_GameHud_NewStyle_C") || !InViewport(hud))
        {
            if (active != -1) { Log("No active gameplay HUD in the viewport."); }
            active = -1;
            return;
        }

        BYTE* root = Root(hud);
        BYTE* panel = Is(root, "CanvasPanel") ? Child(root, 0) : nullptr;
        const float dpi = ViewportScale(hud);
        if (!Is(panel, "CanvasPanel") || dpi <= 0) return;
        // Only individual edge widgets move. The root and its overlay stay full size.
        frame.hud = {{0, 0, width / double(dpi), height / double(dpi)}, frame.viewport};

        // The item panel and quest panel share a full-width container. Only the quest is right-aligned.
        // Keep boss bars, interaction prompts and the low health overlay in their original positions.
        struct Group { int child; const char* name; int side; Shift shift; };
        static thread_local Group groups[] = {
            { 0, "CanvasPanel_MainBar", 1, {} }, { 1, "CanvasPanel_collection", 1, {} },
            { 2, "CanvasPanel_Skill", 1, {} }, { 6, "CanvasPanel_Saving", -1, {} },
            { 7, "CanvasPanel_CoinsBar", -1, {} }, { 11, "CanvasPanel_Message", -1, {} }
        };
        const float inset = (width - targetWidth) * 0.5f / dpi;
        unsigned moved = 0;
        for (auto& group : groups)
        {
            BYTE* widget = Child(panel, group.child);
            if (!Is(widget, "CanvasPanel") || !Named(widget, group.name)) continue;
            if (group.child == 11)
            {
                widget = Child(widget, 1);
                if (!Is(widget, "UMG_Message_Quest_C")) continue;
            }
            group.shift.Apply(widget, group.side * inset);
            ++moved;
        }
        static thread_local int previousWidth, previousHeight;
        static thread_local float previousInset;
        static thread_local unsigned matched;
        const int index = Index(panel);
        if (active != index || previousWidth != width || previousHeight != height ||
            previousInset != inset || matched != moved)
        {
            if (active != index) ++generation;
            active = index;
            previousWidth = width;
            previousHeight = height;
            previousInset = inset;
            matched = moved;
            Log("UMG_GameHud_NewStyle_C at %dx%d, scale %.4f, HUD width %d to %d. Matched %u of %zu edge groups, inset %.2f UI units.",
                width, height, dpi, width, targetWidth, moved, _countof(groups), inset);
        }
    }
}
