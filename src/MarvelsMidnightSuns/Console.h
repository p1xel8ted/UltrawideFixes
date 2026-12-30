#pragma once

static ObjectList consoleObjects;
static std::atomic<bool> consoleReady;

// UGameplayStatics::SpawnObject takes the class, the outer and a return slot.
struct SpawnParams { BYTE* type; BYTE* outer; BYTE* result; };

static bool SpawnSignature(BYTE* function)
{
    constexpr unsigned nativeStatic = 0x400 | 0x2000;
    return (At<unsigned>(function, 0xB0) & nativeStatic) == nativeStatic &&
        At<BYTE>(function, 0xB4) == 3 && At<WORD>(function, 0xB6) == sizeof(SpawnParams) &&
        At<WORD>(function, 0xB8) == offsetof(SpawnParams, result);
}

static bool EngineCode(BYTE* code)
{
    MEMORY_BASIC_INFORMATION page{};
    return ReadableImageRange(code - g_base, 1) && VirtualQuery(code, &page, sizeof(page)) &&
        (page.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
}

// Follow Lyall's approach in P3RFix. Let Unreal construct and own the console
// on the game thread, using this game's console class and key bindings.
static void EnsureConsole(BYTE* player)
{
    static BYTE *checked, *failed;
    static int attempts;
    static ULONGLONG next;
    BYTE* viewport = player ? At<BYTE*>(player, 0x70) : nullptr;
    if (!viewport || viewport == failed || !*consoleObjects.blocks) return;
    if (viewport != checked)
    {
        if (!Inherits(ClassOf(player), "LocalPlayer") || !Inherits(ClassOf(viewport), "GameViewportClient")) return;
        checked = viewport;
        attempts = 0;
    }
    BYTE*& console = At<BYTE*>(viewport, 0x40);
    if (console || GetTickCount64() < next) return;
    next = GetTickCount64() + 1000;
    BYTE* engine = At<BYTE*>(viewport, 0x20);
    if (!Inherits(ClassOf(engine), "Engine") || At<BYTE*>(engine, 0x7A0) != viewport) return;
    BYTE* type = At<BYTE*>(engine, 0xF0);
    if (!type) return;
    if (!Inherits(type, "Console"))
    {
        failed = viewport;
        Log("Unreal console: the engine's console class did not match.");
        return;
    }

    BYTE *statics = nullptr, *spawn = nullptr, *input = nullptr;
    for (int i = 0, end = *consoleObjects.count; i < end && !(statics && spawn && input); ++i)
    {
        BYTE* object = consoleObjects.Get(i);
        if (Named(object, "Default__GameplayStatics") && Named(ClassOf(object), "GameplayStatics")) statics = object;
        else if (Named(object, "SpawnObject") && Named(ClassOf(object), "Function") &&
            Named(At<BYTE*>(object, 0x20), "GameplayStatics")) spawn = object;
        else if (Named(object, "Default__InputSettings") && Named(ClassOf(object), "InputSettings")) input = object;
    }
    if (!statics || !spawn)
    {
        if (++attempts < 10) return;
        failed = viewport;
        Log("Unreal console: GameplayStatics.SpawnObject was not registered.");
        return;
    }
    // Stop re-entry while Unreal constructs the console. If a check fails, leave
    // this viewport alone. A replacement viewport gets its own check.
    failed = viewport;
    if (At<BYTE*>(spawn, 0x20) != ClassOf(statics) || !SpawnSignature(spawn))
    {
        Log("Unreal console: could not verify GameplayStatics.SpawnObject.");
        return;
    }
    using ProcessEvent = void(*)(BYTE*, BYTE*, void*);
    constexpr int processEventSlot = 0x43;
    ProcessEvent* table = At<ProcessEvent*>(statics, 0);
    if (!ReadableImageRange(reinterpret_cast<BYTE*>(table) - g_base, (processEventSlot + 1) * sizeof(ProcessEvent)) ||
        !EngineCode(reinterpret_cast<BYTE*>(table[processEventSlot])))
    {
        Log("Unreal console: could not verify ProcessEvent.");
        return;
    }
    SpawnParams args{ type, viewport };
    table[processEventSlot](statics, spawn, &args);
    if (console || ClassOf(args.result) != type || At<BYTE*>(args.result, 0x20) != viewport)
    {
        Log("Unreal console: SpawnObject did not return a console for this viewport.");
        return;
    }
    console = args.result;
    failed = nullptr;
    BYTE* keys = input && At<int>(input, 0x138) > 0 ? At<BYTE*>(input, 0x130) : nullptr;
    int length = 0;
    const char* key = keys ? NameForId(At<unsigned>(keys, 0), length) : nullptr;
    if (key) Log("Unreal console: ready. First console key: %.*s.", length, key);
    else Log("Unreal console: ready. No console key found.");
}
