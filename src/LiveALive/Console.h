#pragma once

#include <atomic>

namespace Console
{
static std::atomic<bool> ready{ false };

// UGameplayStatics::SpawnObject takes an object class and an outer. Unreal
// owns the result. The viewport keeps it alive through ViewportConsole.
struct SpawnParams { BYTE *type, *outer, *result; };
static_assert(sizeof(SpawnParams) == 24 && offsetof(SpawnParams, result) == 16);

template<class T> static T& At(BYTE* p, int offset)
{
    return *reinterpret_cast<T*>(p + offset);
}

static bool ReadName(const BYTE* key, char (&text)[64])
{
    unsigned id;
    if (!key || !ReadProcessMemory(GetCurrentProcess(), key, &id, sizeof(id), nullptr) ||
        (id >> 16) >= 8192) return false;
    const BYTE* block = At<BYTE*>(names, 16 + (id >> 16) * 8);
    if (!block) return false;
    const BYTE* entry = block + 2 * (id & 65535);
    WORD header;
    if (!ReadProcessMemory(GetCurrentProcess(), entry, &header, sizeof(header), nullptr)) return false;
    const size_t length = header >> 6;
    if ((header & 1) || !length || length >= sizeof(text) ||
        !ReadProcessMemory(GetCurrentProcess(), entry + 2, text, length, nullptr)) return false;
    text[length] = 0;
    return true;
}

static void LogBinding(BYTE* input)
{
    // Only the first FKey in InputSettings.ConsoleKeys. Never read commands.
    char key[64];
    if (input && At<int>(Arena::Type(input), 0x58) >= 0x140 &&
        At<int>(input, 0x138) > 0 && At<int>(input, 0x138) <= At<int>(input, 0x13c) &&
        ReadName(At<BYTE*>(input, 0x130), key))
        Log("Unreal console: ready. First console key: %s.", key);
    else Log("Unreal console: ready. Could not read the console key.");
}

// On this UE 4.27 build the first reflected property of GameViewportClient
// is ViewportConsole. Check the live FObjectProperty before writing the slot.
static bool SlotMatches(BYTE* viewport, BYTE* type)
{
    BYTE* owner = Arena::Type(viewport);
    BYTE* property = At<BYTE*>(owner, 0x50);
    alignas(8) BYTE field[0x80];
    char name[64];
    return property && ReadProcessMemory(GetCurrentProcess(), property, field, sizeof(field), nullptr) &&
        At<BYTE*>(field, 0x10) == owner && field[0x18] &&
        ReadName(field + 0x28, name) && !strcmp(name, "ViewportConsole") &&
        At<int>(field, 0x38) == 1 && At<int>(field, 0x3c) == sizeof(BYTE*) &&
        At<int>(field, 0x4c) == 0x40 && At<BYTE*>(field, 0x78) == type;
}

static bool SpawnMatches(BYTE* statics, BYTE* spawn)
{
    constexpr unsigned nativeStatic = 0x400 | 0x2000;
    return statics && spawn && Arena::Outer(spawn) == Arena::Type(statics) &&
        (At<unsigned>(spawn, 0xb0) & nativeStatic) == nativeStatic &&
        spawn[0xb4] == 3 && At<WORD>(spawn, 0xb6) == sizeof(SpawnParams) &&
        At<WORD>(spawn, 0xb8) == offsetof(SpawnParams, result);
}

struct Bindings
{
    BYTE *viewport, *statics, *spawn, *input;

    bool Find(BYTE* context)
    {
        // Include the two class default objects. The ordinary actor lookup
        // deliberately skips them. Reject objects awaiting destruction.
        for (int i = 0, end = *objectCount; i < end; ++i)
        {
            BYTE* chunk = (*chunks)[i >> 16];
            if (!chunk) continue;
            BYTE* item = chunk + (i & 65535) * 24;
            if (At<unsigned>(item, 8) & 0x30000000) continue;
            BYTE* obj = At<BYTE*>(item, 0);
            if (!obj || At<int>(obj, 12) != i || (At<unsigned>(obj, 8) & 0x18000)) continue;
            BYTE* cls = Arena::Type(obj);
            if (At<unsigned>(obj, 8) & 0x10)
            {
                if (Named(obj, "Default__GameplayStatics") && Named(cls, "GameplayStatics")) statics = obj;
                else if (Named(obj, "Default__InputSettings") && Named(cls, "InputSettings")) input = obj;
            }
            else if (Named(obj, "SpawnObject") && Named(cls, "Function") &&
                Named(Arena::Outer(obj), "GameplayStatics")) spawn = obj;
            else if (Named(cls, "GameViewportClient") && At<int>(cls, 0x58) >= 0x80 &&
                At<BYTE*>(obj, 0x78) == context)
            {
                if (viewport) return false;
                viewport = obj;
            }
        }
        return viewport != nullptr;
    }
};

// Called only by the game thread's scene view. A replacement viewport gets
// its own check. Never dereference the previous viewport after a map change.
static void Ensure()
{
    if (!ready.load()) return;
    static ULONGLONG next;
    static BYTE* failed;
    static int slot = -1;
    const ULONGLONG now = GetTickCount64();
    if (now < next || !*chunks || *objectCount < 1 || *objectCount > 0x1000000) return;
    next = now + 1000;
    BYTE* context = At<BYTE*>(currentWorld, 0);
    if (!context) return;
    BYTE* known = Arena::Object(slot);
    if (known && Named(Arena::Type(known), "GameViewportClient") && At<BYTE*>(known, 0x78) == context &&
        (known == failed || At<BYTE*>(known, 0x40))) return;

    Bindings found{};
    if (!found.Find(context)) return;
    BYTE* viewport = found.viewport;
    slot = At<int>(viewport, 12);
    if (viewport == failed || At<BYTE*>(viewport, 0x40)) return;
    BYTE* engine = Arena::Reference(viewport, 0x20);
    if (!engine || !Named(Arena::Type(engine), "GameEngine") ||
        At<int>(Arena::Type(engine), 0x58) < 0x788 || At<BYTE*>(engine, 0x780) != viewport) return;
    BYTE* type = Arena::Reference(engine, 0xf0);
    if (!type) return;
    failed = viewport;
    if (!Named(Arena::Type(type), "Class") || !Named(type, "Console") || !SlotMatches(viewport, type))
    {
        Log("Unreal console: unexpected console class or viewport property.");
        return;
    }
    if (!SpawnMatches(found.statics, found.spawn))
    {
        Log("Unreal console: could not verify GameplayStatics.SpawnObject.");
        return;
    }
    SpawnParams args{ type, viewport, nullptr };
    processEvent(found.statics, found.spawn, &args);
    if (!args.result || Arena::Object(slot) != viewport || At<BYTE*>(currentWorld, 0) != context ||
        Arena::Reference(viewport, 0x20) != engine || At<BYTE*>(engine, 0x780) != viewport ||
        At<BYTE*>(viewport, 0x78) != context || At<BYTE*>(viewport, 0x40) ||
        Arena::Object(At<int>(args.result, 12)) != args.result ||
        Arena::Type(args.result) != type || Arena::Outer(args.result) != viewport)
    {
        Log("Unreal console: creation or viewport check failed.");
        return;
    }
    At<BYTE*>(viewport, 0x40) = args.result;
    failed = nullptr;
    LogBinding(found.input);
}

static void Install(bool enabled, bool hooks)
{
    if (!enabled)
    {
        Log("Unreal console: EnableConsole is off.");
        return;
    }
    ready = InstallFeature("Unreal console", {
        Require("scene view and widget events", hooks && currentWorld && names && processEvent),
        Require(objects), Require("object table", chunks && objectCount &&
            reinterpret_cast<BYTE*>(chunks) + 0x14 == reinterpret_cast<BYTE*>(objectCount)) });
}
}
