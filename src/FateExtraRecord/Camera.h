#pragma once
#include <intrin.h>

// The game's own camera maths: view, which side keeps its angle, viewport, result.
static Target projection = { "camera projection", "48 8B C4 48 89 58 08 48 89 78 10 55 48 8D 68 ? 48 81 EC ? ? ? ? F6 41 30 01 49 8B F9 0F 29 78 D8 48 8B D9" };
static Target playerView = { "player view", "40 55 56 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC 50 09 00 00" };
static Target viewCall = { "player projection call", "41 0F B6 96 94 00 00 00 48 8D 8D ? ? ? ? 4C 8B CE 4D 8B C7 E8 ? ? ? ? 48 8B 0D ? ? ? ? 48 8D 05" };
static constexpr int ViewOperand = 22;
// In battle the game backs the camera away until everyone is far enough from the top and bottom of the screen.
static Target framingCall = { "battle framing projection call", "0F 29 95 B0 00 00 00 0F 58 DE 0F 29 9D C0 00 00 00 E8 ? ? ? ? F3 0F 10 05 ? ? ? ? 0F 28 D7" };
static constexpr int FramingOperand = 18;

struct ViewInfo
{
    BYTE start[0x18];
    float fov;              // side to side, in degrees
    BYTE more[0x10];
    float aspect;           // 0x2C
    BYTE flags;             // 0x30, bit 0 keeps the picture at that shape and adds the bars
    BYTE pad[3];
    BYTE orthographic;      // 0x34
};
static_assert(offsetof(ViewInfo, fov) == 0x18 && offsetof(ViewInfo, aspect) == 0x2C &&
    offsetof(ViewInfo, flags) == 0x30 && offsetof(ViewInfo, orthographic) == 0x34);

struct ProjectionData
{
    BYTE originAndRotation[0x50];
    float matrix[16];
    RECT full, fitted;
};
static_assert(offsetof(ProjectionData, full) == 0x90 && offsetof(ProjectionData, fitted) == 0xA0);

static constexpr float wide = 16 / 9.f;
static constexpr float halfDegrees = 0.00872664626f;    // degrees to half an angle in radians

// The side to side angle that shows what a 16:9 screen shows, plus whatever else fits at the sides.
// shape is the picture the camera's own angle belongs to.
static float FittedAngle(float fov, float shape, float screen, int percent)
{
    float half = tanf(max(fov, .001f) * halfDegrees);
    if (percent != 100)
    {
        const float upright = min(170.f, 2 * atanf(half / shape) / (2 * halfDegrees) * percent / 100);
        half = tanf(upright * halfDegrees) * shape;
    }
    if (screen > shape) half *= screen / shape;
    return atanf(half) / halfDegrees;
}

static const BYTE *afterView, *afterFraming;
static thread_local BYTE* viewActor;        // whatever the player is now looking through
static thread_local bool playing;           // and whether the player steers it

static void LogView(const ViewInfo* view, float fov, BYTE axis, float width, float height, bool boxed, int percent,
    const ProjectionData* data)
{
    static thread_local BYTE* lastActor;
    static thread_local float lastWidth, lastHeight, lastAspect;
    static thread_local int lastState = -1;
    const int state = int(boxed) | (percent << 1) | (axis << 12);
    if (viewActor == lastActor && width == lastWidth && height == lastHeight && view->aspect == lastAspect &&
        state == lastState) return;
    lastActor = viewActor;
    lastWidth = width;
    lastHeight = height;
    lastAspect = view->aspect;
    lastState = state;
    int length = 0;
    const char* name = NameOf(ClassOf(viewActor), length);
    Log("Camera \"%.*s\" on a %.0fx%.0f screen: angle %.1f to %.1f, shape %.3f, side kept %d, %s, view multiplier %d%%, picture %ldx%ld.",
        name ? length : 0, name ? name : "", width, height, fov, view->fov, view->aspect, axis,
        boxed ? "bars removed" : "no bars", percent,
        data->fitted.right - data->fitted.left, data->fitted.bottom - data->fitted.top);
}

static void (*calculate)(ViewInfo*, BYTE, void*, ProjectionData*);
static void Calculate(ViewInfo* view, BYTE axis, void* viewport, ProjectionData* data)
{
    const void* caller = _ReturnAddress();
    const bool player = caller == afterView, framing = caller == afterFraming;
    const RECT full = data->full;
    const float width = float(full.right - full.left), height = float(full.bottom - full.top);
    // Menus can hold small 3D views of their own. Those keep the shape the game gave them.
    if ((!player && !framing) || view->orthographic || width < 1 || height < 1)
    {
        calculate(view, axis, viewport, data);
        return;
    }

    if (player)
    {
        settings.Read();
        screenWidth = int(width);
        screenHeight = int(height);
    }
    const float fov = view->fov;
    const BYTE flags = view->flags;
    const bool boxed = (flags & 1) && view->aspect > .1f;
    const int percent = player && playing ? settings.fov.load() : 100;
    view->flags &= ~1;
    view->fov = FittedAngle(fov, boxed ? view->aspect : wide, width / height, percent);
    calculate(view, 1, viewport, data);
    if (player) LogView(view, fov, axis, width, height, boxed, percent, data);
    view->fov = fov;
    view->flags = flags;
}

// Battles, conversations and cutscenes look through cameras of their own.
static bool PlayerSteers(BYTE* actor)
{
    static thread_local BYTE* last;
    static thread_local bool steers;
    BYTE* type = ClassOf(actor);
    if (type == last) return steers;
    last = type;
    steers = Inherits(type, "BP_HXPlayerCameraBase_C");
    int length = 0;
    const char* name = NameOf(type, length);
    Log("Looking through \"%.*s\": %s.", name ? length : 0, name ? name : "", steers ?
        "used in play, the view multiplier applies" : "not steered by the player, view multiplier off");
    return steers;
}

static void EnsureConsole(BYTE* player);
static void ExtendTitle(BYTE* camera);
static void WidenPrompts(BYTE* controller);

static bool (*getView)(BYTE*, void*, int, ProjectionData*);
static bool GetView(BYTE* player, void* viewport, int eye, ProjectionData* data)
{
    BYTE* controller = player ? At<BYTE*>(player, 0x30) : nullptr;
    BYTE* manager = controller ? At<BYTE*>(controller, 0x2B8) : nullptr;
    viewActor = manager ? At<BYTE*>(manager, 0x1010) : nullptr;
    playing = PlayerSteers(viewActor);
    const bool drawn = getView(player, viewport, eye, data);
    playing = false;
    if (drawn) EnsureConsole(player);
    if (drawn) ExtendTitle(viewActor);
    if (drawn) WidenPrompts(controller);
    return drawn;
}

static bool InstallCamera(const char* name)
{
    const bool player = CallsTarget(viewCall, ViewOperand, projection);
    const bool framing = CallsTarget(framingCall, FramingOperand, projection);
    if (player) afterView = viewCall.at + ViewOperand + 4;
    if (framing) afterFraming = framingCall.at + FramingOperand + 4;
    else Log("%s: the battle framing call was not found, so battle cameras may stand further back than at 16:9.", name);
    return InstallFeature(name, { Require("player projection call", player), Require("name table", FindNames()),
        Detour(projection, &Calculate, &calculate), Detour(playerView, &GetView, &getView) });
}
