#pragma once

static bool consoleReady;

// What GameplayStatics.SpawnObject takes and returns.
struct SpawnValues { BYTE* type; BYTE* outer; BYTE* result; };

static bool SpawnMatches(BYTE* function)
{
    constexpr unsigned nativeStatic = 0x400 | 0x2000;
    return (At<unsigned>(function, 0xB0) & nativeStatic) == nativeStatic && At<BYTE>(function, 0xB4) == 3 &&
        At<WORD>(function, 0xB6) == sizeof(SpawnValues) && At<WORD>(function, 0xB8) == offsetof(SpawnValues, result);
}

// Shipping builds leave the console out. Have the game make its own, on its own thread.
static void EnsureConsole(BYTE* player)
{
    static BYTE* done;
    static int attempts;
    static ULONGLONG next;
    if (!consoleReady) return;
    BYTE* viewport = At<BYTE*>(player, 0x70);
    if (!viewport || viewport == done || GetTickCount64() < next) return;
    next = GetTickCount64() + 1000;
    if (!Inherits(ClassOf(viewport), "GameViewportClient")) return;
    BYTE*& console = At<BYTE*>(viewport, 0x40);
    if (console)
    {
        done = viewport;
        Log("Unreal console: the game already has one.");
        return;
    }
    BYTE* engine = OuterOf(viewport);
    if (!Inherits(ClassOf(engine), "Engine") || At<BYTE*>(engine, 0x780) != viewport) return;
    BYTE* type = At<BYTE*>(engine, 0xF0);
    if (!Inherits(type, "Console"))
    {
        done = viewport;
        Log("Unreal console: off, the engine has no console class.");
        return;
    }

    BYTE *statics = nullptr, *spawn = nullptr, *input = nullptr;
    for (int i = 0, end = objects.Count(); i < end && !(statics && spawn && input); ++i)
    {
        BYTE* object = objects.Get(i);
        if (!object) continue;
        if (Named(object, "Default__GameplayStatics")) statics = object;
        else if (Named(object, "SpawnObject") && Named(OuterOf(object), "GameplayStatics")) spawn = object;
        else if (Named(object, "Default__InputSettings")) input = object;
    }
    if (!statics || !spawn)
    {
        if (++attempts < 10) return;
        done = viewport;
        Log("Unreal console: off, the game's object maker was not found.");
        return;
    }
    done = viewport;
    if (OuterOf(spawn) != ClassOf(statics) || !SpawnMatches(spawn))
    {
        Log("Unreal console: off, the game's object maker is not as expected.");
        return;
    }
    SpawnValues values{ type, viewport };
    reinterpret_cast<ProcessEventFn>(processEvent.at)(statics, spawn, &values);
    if (console || ClassOf(values.result) != type || OuterOf(values.result) != viewport)
    {
        Log("Unreal console: off, the game did not make one.");
        return;
    }
    console = values.result;
    BYTE* keys = input && At<int>(input, 0x138) > 0 ? At<BYTE*>(input, 0x130) : nullptr;
    int length = 0;
    const char* key = keys ? NameForId(At<unsigned>(keys, 0), length) : nullptr;
    Log("Unreal console: ready, opens with %.*s.", key ? length : 14, key ? key : "no key set yet");
}

static bool InstallConsole(const char* name)
{
    if (!settings.enableConsole)
    {
        Log("%s: EnableConsole is off, nothing changed.", name);
        return true;
    }
    consoleReady = InstallFeature(name, { Require("player view hook", getView != nullptr), Require(processEvent),
        Require("object list", objects.Find()) });
    return consoleReady;
}
