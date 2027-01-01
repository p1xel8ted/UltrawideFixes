#pragma once

// UE 4.27.2, Kena 2.08. Resolve the active viewport on the widget thread.
static bool Named(BYTE* object, const wchar_t* name)
{
    if (!object) return false;
    wchar_t buf[1024];
    Text text{buf, 0, _countof(buf)};
    reinterpret_cast<void(*)(BYTE*, Text*)>(Name.at)(object + 0x18, &text);
    return text.length > 0 && !wcscmp(buf, name);
}

static bool Derived(BYTE* type, const wchar_t* name)
{
    for (int i = 0; type && i < 32; ++i, type = Link(type, 0x40))
    {
        if (Named(type, name)) return true;
    }
    return false;
}

static BYTE* LiveObject(int index)
{
    BYTE* chunk = (*chunks)[index >> 16];
    if (!chunk) return nullptr;
    BYTE* item = chunk + 24 * (index & 65535);
    return (item[11] & 0x30) ? nullptr : Link(item, 0);
}

static BYTE* CurrentViewport(BYTE* pc)
{
    BYTE* player = Link(pc, 0x2a0);
    if (Is(player, L"LocalPlayer") && Link(player, 0x30) == pc) return Link(player, 0x70);

    // The title menu predates the gameplay controller. Skip the class default
    // and require the live engine to point back to this viewport.
    for (int i = 0; i < *count; ++i)
    {
        BYTE* object = LiveObject(i);
        if (!Is(object, L"MochiViewportClient")) continue;
        BYTE* owner = Link(object, 0x20);
        if (Is(owner, L"GameEngine") && Link(owner, 0x780) == object) return object;
    }
    return nullptr;
}

static void EnsureConsole(BYTE* pc)
{
    static BYTE* attempted;
    if (!*chunks || *count <= 0 || *count > 4000000) return;
    BYTE* viewport = CurrentViewport(pc);
    if (!viewport || viewport == attempted || !Derived(Link(viewport, 0x10), L"GameViewportClient")) return;
    BYTE* engine = Link(viewport, 0x20);
    if (!Derived(Link(engine, 0x10), L"Engine") || Link(engine, 0x780) != viewport || Link(viewport, 0x40)) return;
    BYTE* type = Link(engine, 0xf0);
    if (!Derived(type, L"Console")) return;
    attempted = viewport;
    BYTE *statics = nullptr, *spawn = nullptr;
    for (int i = 0; i < *count && !(statics && spawn); ++i)
    {
        BYTE* object = LiveObject(i);
        if (!object) continue;
        if (Named(object, L"Default__GameplayStatics") && Is(object, L"GameplayStatics")) { statics = object; }
        else if (Named(object, L"SpawnObject") && Is(object, L"Function") &&
            Named(Link(object, 0x20), L"GameplayStatics")) { spawn = object; }
    }
    struct Args { BYTE* type; BYTE* outer; BYTE* result; } args{type, viewport};
    if (!statics || !spawn || Link(spawn, 0x20) != Link(statics, 0x10) ||
        (*reinterpret_cast<unsigned*>(spawn + 0xb0) & 0x2400) != 0x2400 ||
        spawn[0xb4] != 3 || *reinterpret_cast<WORD*>(spawn + 0xb6) != sizeof(args) ||
        *reinterpret_cast<WORD*>(spawn + 0xb8) != offsetof(Args, result) ||
        Link(Link(statics, 0), 0x44 * sizeof(void*)) != ProcessEvent.at)
    {
        Log("Console unavailable: GameplayStatics.SpawnObject or ProcessEvent did not match.");
        return;
    }
    reinterpret_cast<void(*)(BYTE*, BYTE*, Args*)>(ProcessEvent.at)(statics, spawn, &args);
    if (Link(viewport, 0x40) || Link(args.result, 0x10) != type || Link(args.result, 0x20) != viewport)
    {
        Log("Console unavailable: unexpected SpawnObject result.");
        return;
    }
    *reinterpret_cast<BYTE**>(viewport + 0x40) = args.result;
    Log("Unreal console attached to the player viewport. Default keys include tilde and F10.");
}
