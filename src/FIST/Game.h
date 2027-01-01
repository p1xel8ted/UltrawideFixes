#pragma once
#include <intrin.h>
#include "Controls.h"
#include "Resolution.h"
#include "Hud.h"
#include "Menu.h"

static Target projection = { "FMinimalViewInfo projection",
    "48 8B C4 48 89 58 10 48 89 78 18 55 48 8D 68 D8 48 81 EC ? ? ? ? F6 41 30 01 49 8B F9 0F 29 78 D8 48 8B D9" };
static Target bounds = { "constrained viewport",
    "F3 0F 10 51 2C 48 8D 55 ? 49 8B C8 49 81 C1 90 00 00 00 E8 ? ? ? ? 8B 08 89 8F A0 00 00 00" };
static Target matrix = { "perspective matrix",
    "44 0F 11 4F 50 0F 11 67 60 0F 11 5F 70 0F 11 AF 80 00 00 00" };
static Target local = { "local player projection call",
    "41 0F B6 96 94 00 00 00 48 8D 8D ? ? ? ? 4C 8B CE 4D 8B C7 E8 ? ? ? ? 48 8B 0D ? ? ? ? 48 8D 54 24 70" };

static BYTE* ObjectField(BYTE*, size_t);
#include "Console.h"
#include "Lens.h"
#include "Startup.h"

static const std::initializer_list<Target*> Targets = {
    &Console::event, &Lens::endView, &Lens::player,
    &Startup::setup, &Startup::config,
    &projection, &bounds, &matrix, &local, &Menu::addScreen, &Menu::renderScale,
    &Hud::worldRef, &Hud::modeRef, &Hud::namesRef, &Hud::objectsRef, &Hud::treeRef,
    &Hud::childAt, &Hud::inViewport, &Hud::scale, &Hud::translate, &Hud::hudRef,
    &Resolution::parser, &Resolution::setSize, &Resolution::refresh, &Resolution::grow,
    &Resolution::load, &Resolution::save, &Resolution::saved
};

static BYTE* ObjectField(BYTE* object, size_t offset)
{
    if (!Hud::Live(object) || !Hud::Readable(object, offset + sizeof(void*))) return nullptr;
    return *reinterpret_cast<BYTE**>(object + offset);
}

// FIST spawns BP_Player_C. Walk the superclass chain so its native
// ZingangPlayerCharacter base matches without accepting unrelated pawns.
static bool PlayerCharacter(BYTE* pawn)
{
    BYTE* type = ObjectField(pawn, 0x10);
    for (int depth = 0; type && depth < 32; ++depth)
    {
        if (Hud::Named(type, "ZingangPlayerCharacter")) return true;
        type = ObjectField(type, 0x40);
    }
    return false;
}

static bool PlayerView()
{
    // Follow the local player through its controller. A cut to a different
    // target or a blend away from the pawn must keep the scripted lens.
    if (!Hud::Ready()) return false;
    BYTE* instance = ObjectField(Hud::World(), 0x180);
    if (!Hud::Live(instance) || !Hud::Readable(instance, 0x48)) return false;
    BYTE** players = *reinterpret_cast<BYTE***>(instance + 0x38);
    if (*reinterpret_cast<int*>(instance + 0x40) != 1 || !Hud::Readable(players, sizeof(void*))) return false;
    BYTE* controller = ObjectField(players[0], 0x30);
    BYTE* camera = ObjectField(controller, 0x2B8);
    if (!Hud::Is(camera, "ZingangPlayerCameraManager") || ObjectField(camera, 0x220) != controller) return false;
    BYTE* pawn = ObjectField(controller, 0x250);
    return PlayerCharacter(pawn) && ObjectField(camera, 0xFD0) == pawn &&
        Hud::Readable(camera, 0x1688) && !ObjectField(camera, 0x1680);
}

static void (*calculate)(BYTE*, BYTE, void*, Framing::View*);
static void Calculate(BYTE* view, BYTE axis, void* viewport, Framing::View* data)
{
    calculate(view, axis, viewport, data);
    // Other scene views have their own viewport and lens.
    if (_ReturnAddress() != local.at + 26) return;
    if (!view || !data || !Framing::Valid(*data) || view[0x34] != 0 || axis > 2) return;

    const int width = data->full.right, height = data->full.bottom;
    const bool constrained = (view[0x30] & 1) != 0;
    HWND window = Controls::Window();
    Controls::Read();
    Console::Ensure();
    const bool gameplay = PlayerView();
    const int percent = gameplay ? Controls::fov : 100;
    static thread_local int lastWorld = -2, lastGameplay = -1;
    const int world = Hud::Ready() ? Hud::Index(Hud::World()) : -1;
    if (world != lastWorld || int(gameplay) != lastGameplay)
    {
        Log("World object %d. %s", world, gameplay ?
            "Following the player with the gameplay FOV." : "Keeping the menu or scripted camera's FOV.");
        lastWorld = world;
        lastGameplay = gameplay;
    }

    const float originalX = data->m[0], originalY = data->m[5];
    const RECT fitted = data->fitted;
    Framing::Fit(*data, axis, constrained, percent);

    const int hud = Framing::Width(width, height, Controls::hud);
    const int menu = Framing::Width(width, height, Controls::menu);
    static thread_local NativeDisplay::Diagnostics display;
    NativeDisplay::Frame frame{};
    frame.viewport = {0, 0, double(width), double(height)};
    RECT client{};
    if (window && !IsIconic(window) && GetClientRect(window, &client))
        frame.client = {0, 0, double(client.right), double(client.bottom)};
    Hud::Update(width, height, hud, frame);
    Menu::Update(width, height, menu, frame);
    frame.rebuild = Hud::generation + Menu::generation;
    display.report(frame, Log);

    static thread_local RECT lastFull{}, lastFitted{};
    static thread_local int lastAxis = -1, lastPercent;
    if (lastPercent != percent || lastAxis != axis || !EqualRect(&lastFull, &data->full) ||
        !EqualRect(&lastFitted, &fitted))
    {
        Log("Camera %ldx%ld to %dx%d, axis %u, constrained %d, scales %.5f %.5f to %.5f %.5f, FOV %d%%.",
            fitted.right - fitted.left, fitted.bottom - fitted.top, width, height, axis, constrained,
            originalX, originalY, data->m[0], data->m[5], percent);
        lastFull = data->full;
        lastFitted = fitted;
        lastAxis = axis;
        lastPercent = percent;
    }
}

static bool InstallCamera()
{
    return InstallFeature("Camera and per-view layout", {
        Require("projection fields", Found(projection) && Found(bounds) && Found(matrix) &&
            projection.at + 0x55 == bounds.at && projection.at + 0x260 == matrix.at),
        Require("local player projection", CallsTarget(local, 22, projection)),
        Detour(projection, &Calculate, &calculate)
    });
}

static void InstallGameFeatures(HMODULE module)
{
    const DWORD length = GetModuleFileNameW(module, Controls::ini, MAX_PATH);
    if (length <= 4 || length >= MAX_PATH) return;
    wcscpy_s(Controls::ini + length - 4, 5, L".ini");
    Controls::Read(true);
    Startup::Install();
    Resolution::Install(Controls::ini);
    Hud::Install();
    Menu::Install();
    Console::Install();
    Lens::Install();
    InstallCamera();
}
