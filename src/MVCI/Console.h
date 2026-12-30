#pragma once
#include <atomic>

namespace Console
{
// UGameplayStatics::SpawnObject takes a class and an outer. MVCI's generated
// exec wrapper calls this native implementation, which validates the class.
static Target Spawn = { "spawn object", "48 89 4C 24 ? 53 48 83 EC 40 48 8B DA 33 D2 E8 ? ? ? ? 84 C0 75 ? 33 C0 48 83 C4 40 5B C3 48 85 DB 74 ? 48 8B 44 24 ? 48 89 7C 24 ?" };
static Target CanSpawn = { "spawn class check", "48 89 4C 24 ? 53 48 83 EC 20 0F B6 DA 48 85 C9 74 ? 48 8D 0D ? ? ? ? E8 ? ? ? ? 4C 8B C0 48 8B 44 24 ? 48 8B C8 48 85 C0 74 ? 66 90 49 3B C8 74 ? 48 8B 49 30 48 85 C9 75 ? 32 C0 48 83 C4 20 5B C3" };
// The game's viewport clears ViewportConsole at +0x38 and looks up its
// own index in the engine's object array. Check both operands and the slot.
static Target ViewportReset = { "viewport console reset", "48 89 5C 24 ? 57 48 83 EC 20 33 FF 48 8B D9 48 89 79 38 E8 ? ? ? ? 48 63 43 0C 3B 05 ? ? ? ? 7D ? 48 8D 0C 40 48 8B 05 ? ? ? ? 81 64 C8 08 FF FF FF BF" };

struct ObjectItem { BYTE* object; unsigned flags; BYTE pad[12]; };
struct Objects { ObjectItem* items; int capacity, count; };
static_assert(sizeof(ObjectItem) == 24 && offsetof(Objects, count) == 12);
static Objects* objects;
static BYTE** names;
static std::atomic<bool> ready{false};
using SpawnFn = BYTE* (*)(BYTE*, BYTE*);

template<class T> static T& At(BYTE* p, int offset)
{
    return *reinterpret_cast<T*>(p + offset);
}

static bool Aligned(const void* p)
{
    return p && !(uintptr_t(p) & 7);
}

static bool Live(BYTE* object)
{
    if (!Aligned(object) || !Aligned(objects->items) || objects->count < 1 ||
        objects->count > objects->capacity || objects->capacity > 0x1000000) return false;
    int i = At<int>(object, 0xC);
    if (i < 0 || i >= objects->count) return false;
    const ObjectItem& item = objects->items[i];
    // Unreachable or pending kill in this version of UE4.
    return item.object == object && !(item.flags & 0x30000000);
}

static const char* Name(int id)
{
    BYTE* table = *names;
    if (!Aligned(table) || id < 0 || id >= 128 * 0x4000 ||
        id >= At<int>(table, 0x400) || id / 0x4000 >= At<int>(table, 0x404)) return nullptr;
    BYTE** chunk = reinterpret_cast<BYTE***>(table)[id / 0x4000];
    if (!Aligned(chunk)) return nullptr;
    BYTE* entry = chunk[id % 0x4000];
    return entry && !(entry[0] & 1) ? reinterpret_cast<char*>(entry + 0x10) : nullptr;
}

static bool Inherits(BYTE* type, const char* expected)
{
    for (int n = 0; n < 32 && Live(type); ++n)
    {
        const char* name = Name(At<int>(type, 0x18));
        if (name && !strcmp(name, expected)) return true;
        type = At<BYTE*>(type, 0x30);
    }
    return false;
}

static void LogBinding()
{
    // InputSettings.ConsoleKeys is a TArray<FKey>. Read only the first
    // binding after the console has been created. Never log typed commands.
    for (int i = 0, end = objects->count; i < end; ++i)
    {
        BYTE* p = objects->items[i].object;
        if (!Live(p) || !(At<unsigned>(p, 8) & 0x10)) continue;
        const char* name = Name(At<int>(p, 0x18));
        if (!name || strcmp(name, "Default__InputSettings") ||
            !Inherits(At<BYTE*>(p, 0x10), "InputSettings")) continue;
        BYTE* keys = At<BYTE*>(p, 0x98);
        int count = At<int>(p, 0xA0);
        if (Aligned(keys) && count > 0 && count <= At<int>(p, 0xA4))
        {
            const char* key = Name(At<int>(keys, 0));
            if (key)
            {
                Log("Unreal console: ready. First console key: %.48s", key);
                return;
            }
        }
        break;
    }
    Log("Unreal console: ready. Could not read the console key.");
}

static bool Allowed(int mode, bool blocked)
{
    // None and Title include the front end. Story, Collection and Mission
    // also use the local viewport. Unknown modes and replays keep stock input.
    return !blocked && (mode == 0 || mode == 1 || mode == 8 || mode == 9 ||
        mode == 16 || LocalFight(mode, false, false, false));
}

static bool Offline()
{
    BYTE* flow = *gameFlow;
    BYTE* settings = *gameSettings;
    if (!Aligned(flow) || !Aligned(settings)) return false;
    using Check = bool (*)();
    return Allowed(flow[0xB9], settings[0x5B] || settings[0x59] || flow[0x13F] ||
        Check(Spectator.at)() || Check(Replay.at)() || Check(OnlineReplay.at)());
}

struct Attachment
{
    BYTE *viewport, *console, *failed;
    int index;
    bool busy;

    void Update(BYTE* player, bool allowed, SpawnFn create)
    {
        if (busy || !Live(player)) return;
        BYTE* current = At<BYTE*>(player, 0x58);
        if (!Live(current)) return;
        BYTE** table = At<BYTE**>(current, 0);
        if (!Aligned(table) || !ReadableImageRange(uintptr_t(table) - uintptr_t(g_base), 0x258) ||
            table[0x250 / sizeof(BYTE*)] != ViewportReset.at) return;

        BYTE*& slot = At<BYTE*>(current, 0x38);
        if (current == viewport && slot && slot == console && Live(slot) &&
            At<int>(slot, 0xC) == index && At<BYTE*>(slot, 0x20) == current)
        {
            if (allowed) return;
            // Drop only our reference. Unreal owns the object and collects
            // it as usual. Never dereference an old viewport after a change.
            slot = nullptr;
            Log("Unreal console: removed for non-local play");
        }
        viewport = console = nullptr;
        if (!allowed || slot || current == failed) return;
        if (!Inherits(At<BYTE*>(player, 0x10), "LocalPlayer") ||
            !Inherits(At<BYTE*>(current, 0x10), "GameViewportClient")) return;
        BYTE* engine = At<BYTE*>(current, 0x20);
        if (!Live(engine) || !Inherits(At<BYTE*>(engine, 0x10), "Engine") ||
            At<BYTE*>(engine, 0x5D8) != current) return;
        BYTE* type = At<BYTE*>(engine, 0xD0);
        if (!type) return;
        if (!Inherits(type, "Console"))
        {
            failed = current;
            Log("Unreal console: unexpected engine console class");
            return;
        }

        busy = true;
        BYTE* result = create(type, current);
        busy = false;
        if (!Live(result) || At<BYTE*>(result, 0x10) != type || At<BYTE*>(result, 0x20) != current ||
            At<BYTE*>(engine, 0x5D8) != current || At<BYTE*>(player, 0x58) != current || slot)
        {
            failed = current;
            Log("Unreal console: creation or viewport check failed");
            return;
        }
        viewport = current;
        index = At<int>(result, 0xC);
        console = slot = result;
        failed = nullptr;
        LogBinding();
    }
};

// ULocalPlayer::GetViewPoint runs on the game thread, with both the
// viewport and its outer engine available before menus receive input.
static void Ensure(BYTE* player)
{
    if (!ready.load()) return;
    static Attachment attached{};
    attached.Update(player, Offline(), reinterpret_cast<SpawnFn>(Spawn.at));
}

static void Install(bool enabled)
{
    if (!enabled)
    {
        Log("Unreal console: EnableConsole is off");
        return;
    }
    names = reinterpret_cast<BYTE**>(AddressIn(NameListUse, 3, sizeof(BYTE*)));
    objects = reinterpret_cast<Objects*>(AddressIn(ViewportReset, 43, sizeof(Objects)));
    ready = InstallFeature("Unreal console", {
        Require("player view hook", g_viewPoint != nullptr),
        Require(NameListUse), Require("name table", Aligned(names)),
        Require(ViewportReset), Require("object list", Aligned(objects) &&
            AddressIn(ViewportReset, 30, sizeof(int)) == reinterpret_cast<BYTE*>(&objects->count)),
        Require(FlowInstance), Require(LocalMode), Require(Replay), Require(OnlineReplay), Require(Spectator),
        Require("game mode and fight request", gameFlow && gameSettings),
        Require(Spawn), Require(CanSpawn), Require("spawn class check call", CallsTarget(Spawn, 16, CanSpawn))
    });
}
}
