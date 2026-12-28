#pragma once

static Target projection = { "camera projection", "48 8B C4 48 89 58 10 48 89 78 18 55 48 8D 68 D8 48 81 EC ? ? ? ? F6 41 30 01 49 8B F9 0F 29 78 D8 48 8B D9" };
static Target bounds = { "constrained bounds", "F3 0F 10 51 2C 48 8D 55 ? 49 8B C8 49 81 C1 90 00 00 00 E8 ? ? ? ? 8B 08 89 8F A0 00 00 00" };
static Target matrix = { "projection matrix", "44 0F 11 4F 50 0F 11 67 60 0F 11 5F 70 0F 11 AF 80 00 00 00" };
static Target mode = { "fullscreen setter", "39 91 98 00 00 00 74 ? 85 D2 74 ? 83 FA 01 74 ? C7 81 98 00 00 00 02 00 00 00 E9 ? ? ? ? C7 81 98 00 00 00 01 00 00 00" };
static Target scene = { "scene view caller", "84 C0 0F 84 ? ? ? ? 8B 8F A0 00 00 00 85 C9 0F 88 ? ? ? ? 8B 97 A4 00 00 00 85 D2 0F 88 ? ? ? ? 8B 87 A8 00 00 00" };
static Target logo = { "next startup logo", "83 81 D0 02 00 00 01 8B 81 D0 02 00 00 78 ? 3B 81 10 03 00 00 0F 8C ? ? ? ? C7 81 D0 02 00 00 00 00 00 00 E9" };
static Target world = { "current world", "48 8B 05 ? ? ? ? 48 85 C0 74 ? 48 8B C8 E8 ? ? ? ? FF C8 83 F8 01 0F 96 C0 48 83 C4 20 5B C3" };
static Target pool = { "map name lookup", "4C 8D 05 ? ? ? ? EB ? 48 8D 0D ? ? ? ? E8 ? ? ? ? 4C 8B C0 C6 05 ? ? ? ? 01 48 8B 44 24 30 48 8B D3 48 C1 E8 20 8D 0C 00 49 03 4C F8 10 E8 ? ? ? ? 83 7E 04 00 74 ? 8B 53 08 48 89 6C 24 38" };
static Target events = { "UI events", "40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC ? ? ? ? 48 8D 6C 24 30 48 89 9D ? ? ? ? 48 8B 05 ? ? ? ? 48 33 C5 48 89 85 ? ? ? ? 8B 41 0C 45 33 F6 3B 05 ? ? ? ? 4D 8B F8 48 8B F2 4C 8B E1" };
static const std::initializer_list<Target*> Targets = { &projection, &bounds, &matrix, &mode, &scene, &logo, &world, &pool, &events };
static BYTE* currentWorld;
static BYTE* names;
static void (*processEvent)(BYTE*, BYTE*, void*);
static thread_local bool watchingTitle, titleVisible;

template<size_t N>
static bool Named(const BYTE* obj, const char (&text)[N])
{
    // ProcessEvent supplies live UObjects. Compare only the ASCII part of their FNames.
    if (!obj) return false;
    const unsigned id = *reinterpret_cast<const unsigned*>(obj + 0x18);
    if ((id >> 16) >= 8192) return false;
    const BYTE* block = *reinterpret_cast<BYTE**>(names + 16 + (id >> 16) * 8);
    if (!block) return false;
    const BYTE* entry = block + 2 * (id & 65535);
    const unsigned header = *reinterpret_cast<const unsigned short*>(entry);
    return !(header & 1) && (header >> 6) == N - 1 && !memcmp(entry + 2, text, N - 1);
}
static void Event(BYTE* obj, BYTE* fn, void* args)
{
    if (watchingTitle && Named(obj, "WB_Title_C"))
    {
        if (Named(fn, "OnAnimationFinished_FadeIn"))
        {
            titleVisible = true;
            Log("Title reveal finished. Expanding the background.");
        }
        else if (Named(fn, "OnClosingWindow") || Named(fn, "OnOpeningWindow"))
        {
            titleVisible = false;
            Log("Title transition. Keeping the camera inside the animation.");
        }
    }
    processEvent(obj, fn, args);
}

// Chapter selection uses small dioramas. The sides of the sets end just outside the frame.
static bool KeepBounds(bool wider)
{
    uintptr_t object{};
    unsigned id{};
    HANDLE process = GetCurrentProcess();
    if (!ReadProcessMemory(process, currentWorld, &object, sizeof(object), nullptr) || !object ||
        !ReadProcessMemory(process, (void*)(object + 0x18), &id, sizeof(id), nullptr)) return true;
    static thread_local unsigned previous = UINT_MAX;
    static thread_local bool selection = true;
    if (id != previous)
    {
        const BYTE* level = reinterpret_cast<const BYTE*>(object);
        selection = Named(level, "ChapterSelect_P");
        watchingTitle = Named(level, "Title_P");
        titleVisible = false;
        previous = id;
        Log("World changed. Chapter selection framing %s.", selection ? "on" : "off");
    }
    return (wider && selection) || (watchingTitle && !titleVisible);
}
static void (*nextLogo)(BYTE*);
static void NextLogo(BYTE* widget)
{
    auto& index = *reinterpret_cast<int*>(widget + 0x2d0);
    const int count = *reinterpret_cast<int*>(widget + 0x310);
    Log("Startup logo index %d, count %d.", index, count);
    if (count > 0 && count <= 32 && index >= -1 && index < count)
    {
        index = count - 1;
    }
    nextLogo(widget);
}

static void (*setMode)(void*, BYTE);
static void SetMode(void* settings, BYTE request)
{
    Log("Window mode %u requested, applying %u.", request, request ? request : 1);
    setMode(settings, request ? request : 1);
}

struct ProjectionData
{
    BYTE originAndRotation[0x50];
    float m[16];
    RECT full, fitted;
};
static_assert(offsetof(ProjectionData, full) == 0x90 && offsetof(ProjectionData, fitted) == 0xa0);

static void (*calculate)(BYTE*, BYTE, void*, ProjectionData*);
static void Calculate(BYTE* view, BYTE axis, void* viewport, ProjectionData* data)
{
    calculate(view, axis, viewport, data);
    // Slate asks for the same projection to place the player layer. Keep its original bounds.
    void* caller{};
    if (CaptureStackBackTrace(2, 1, &caller, nullptr) != 1 || caller != scene.at) return;
    const RECT full = data->full, fit = data->fitted;
    if (full.left || full.top || full.right <= 0 || full.bottom <= 0 ||
        full.right > 65536 || full.bottom > 65536 || fit.left < 0 || fit.top < 0 ||
        fit.right > full.right || fit.bottom > full.bottom || fit.right <= fit.left || fit.bottom <= fit.top) return;
    const int w = fit.right - fit.left, h = fit.bottom - fit.top;
    float* m = data->m;
    const float aspect = float(w) / h;
    const bool constrained = (view[0x30] & 1) != 0;
    // Extend the short dimension of a centred 16:9 camera. Leave deliberate crops alone.
    if (constrained && (w == full.right || h == full.bottom) && !KeepBounds(w < full.right) &&
        abs(w * 9 - h * 16) <= 32 && abs(fit.left + fit.right - full.right) <= 1 &&
        abs(fit.top + fit.bottom - full.bottom) <= 1 && m[11] == 1 && m[15] == 0 &&
        m[0] > 0 && m[5] > 0 && fabsf(m[5] / m[0] - aspect) <= 2.f / h)
    {
        const float sx = float(w) / full.right, sy = float(h) / full.bottom;
        m[0] *= sx;
        m[8] *= sx;
        m[5] *= sy;
        m[9] *= sy;
        data->fitted = full;
    }
    static thread_local NativeDisplay::Diagnostics display;
    NativeDisplay::Frame frame{};
    const RECT out = data->fitted;
    frame.viewport = { double(out.left), double(out.top), double(out.right - out.left), double(out.bottom - out.top) };
    frame.render = { 0, 0, double(full.right), double(full.bottom) };
    RECT client{};
    HWND window = GetActiveWindow();
    if (window && !IsIconic(window) && GetClientRect(window, &client))
    {
        frame.client = { 0, 0, double(client.right), double(client.bottom) };
    }
    static thread_local RECT lastInput{}, lastOutput{};
    if (!EqualRect(&lastInput, &fit) || !EqualRect(&lastOutput, &out))
    {
        Log("Camera %dx%d constrained=%d axis=%u, output %.0fx%.0f, scales %.4f %.4f.", w, h, constrained, axis, frame.viewport.width, frame.viewport.height, m[0], m[5]);
        lastInput = fit;
        lastOutput = out;
    }
    display.report(frame, Log);
}

static void InstallGameFeatures(HMODULE module)
{
    currentWorld = AddressIn(world, 3, 8);
    names = AddressIn(pool, 3, 16 + 8192 * 8);
    InstallFeature("Camera", { Require(bounds), Require(matrix), Require(scene),
        Require("world and name table", currentWorld && names && names == AddressIn(pool, 12, 16)),
        Require("projection layout", Found(projection) && projection.at + 0x55 == bounds.at && projection.at + 0x260 == matrix.at),
        Detour(events, &Event, &processEvent), Detour(projection, &Calculate, &calculate) });
    InstallFeature("Borderless", { Detour(mode, &SetMode, &setMode) });
    wchar_t ini[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(module, ini, MAX_PATH);
    if (!length || length >= MAX_PATH || length < 4) return;
    wcscpy_s(ini + length - 4, 5, L".ini");
    const bool skip = GetPrivateProfileIntW(L"02. General", L"SkipIntro", 1, ini) != 0;
    Log("SkipIntro %s.", skip ? "on" : "off");
    if (skip) { InstallFeature("Skip logos", { Detour(logo, &NextLogo, &nextLogo) }); }
}
