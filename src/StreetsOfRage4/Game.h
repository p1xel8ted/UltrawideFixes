#pragma once
#include <cmath>
#include <intrin.h>

// The game is C# compiled ahead of time. Its garbage collector walks the stack, so the hooks here
// only change registers and values, then let the game carry on. They never call the game's own code.
// Windows takes a plain jump out of the middle of a function for its end, and the collector then loses its
// way and closes the game. A 2E in front of the jump does nothing when it runs and stops that.

// Where Windows thinks a function called from "at" was called from, worked out on a made up stack.
static bool FindCaller(BYTE* at, DWORD64& caller, DWORD64& stack)
{
    static DWORD64 memory[0x2000];
    for (size_t i = 0; i < _countof(memory); i++) memory[i] = i;
    DWORD64 base = 0, frame = 0;
    void* handler = nullptr;
    PRUNTIME_FUNCTION function = RtlLookupFunctionEntry((DWORD64)at, &base, nullptr);
    if (!function) return false;
    CONTEXT context{};
    context.Rip = (DWORD64)at;
    context.Rsp = context.Rbp = (DWORD64)&memory[_countof(memory) / 2];
    RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, (DWORD64)at, function, &context, &handler, &frame, nullptr);
    caller = context.Rip;
    stack = context.Rsp - (DWORD64)memory;
    return true;
}

static bool InstallInside(void* change)
{
    NativeMidChange& step = *(NativeMidChange*)change;
    BYTE* at = step.target.at + step.offset;
    DWORD64 caller[2], stack[2];
    if (!FindCaller(at, caller[0], stack[0]) || !step.owner.Install(step.target, step.offset, step.callback)) return false;
    DWORD protection;
    if (at[0] == 0xE9 && VirtualProtect(at, 8, PAGE_EXECUTE_READWRITE, &protection))
    {
        BYTE jump[8];
        memcpy(jump, at, 8);
        int distance = *(int*)(at + 1) - 1;
        jump[0] = 0x2E;
        jump[1] = 0xE9;
        memcpy(jump + 2, &distance, 4);
        InterlockedExchange64((LONG64*)at, *(LONG64*)jump);
        VirtualProtect(at, 8, protection, &protection);
        FlushInstructionCache(GetCurrentProcess(), at, 8);
        if (FindCaller(at, caller[1], stack[1]) && caller[0] == caller[1] && stack[0] == stack[1]) return true;
    }
    bool removed = step.owner.Uninstall();
    Log("Mid-hook \"%s\" %s, the collector could not walk past it", step.target.name, removed ? "taken out again" : "is still in place");
    return false;
}

// For a hook in the middle of a function. It needs six bytes, one more than a plain jump.
static NativeChange Inside(NativeMidChange& change)
{
    NativeChange result = change.Change();
    result.apply = InstallInside;
    return result;
}

static const float NativeAspect = 16.0f / 9.0f;

struct Box { float x, y, w, h; };

// Sets up the picture the game draws into. +0x155 is the switch for the black bars.
static Target PictureSetup{ "picture setup",
    "56 48 81 EC 80 00 00 00 33 C0 48 89 44 24 78 48 89 44 24 68 48 89 44 24 70 48 89 44 24 50 48 8B F1 80 BE 55 01 00 00 00 75" };
// Fits a shape inside a size. The two calls below are where the game works out its 16:9 area.
static Target FitShape{ "16:9 area",
    "56 48 83 EC 40 33 C0 48 89 44 24 30 48 89 44 24 38 48 89 54 24 58 48 8B F1 F3 0F 2C 44 24 5C" };
static Target WindowArea{ "16:9 area of the window",
    "F3 0F 10 15 ? ? ? ? E8 ? ? ? ? F3 0F 6F 44 24 ? F3 0F 7F 44 24" };
static Target TextureArea{ "16:9 area of a texture",
    "F3 0F 10 15 ? ? ? ? E8 ? ? ? ? F3 0F 6F 84 24" };
// Only the full picture passes at the end of a frame turn an area into whole pixels this way.
static Target PassArea{ "full picture passes",
    "F3 0F 2C 02 F3 44 0F 2C 42 04 F3 44 0F 2C 4A 08 F3 0F 2C 52 0C 89 01 44 89 41 04 44 89 49 08 89 51 0C 48 8B C1 C3" };
// Videos are drawn by nearly the same code (B8 instead of B0) and keep their own shape.
static Target WindowDraw{ "final draw to the window",
    "48 83 C0 18 F3 0F 10 00 F3 0F 10 48 04 F3 0F 10 50 08 F3 0F 10 58 0C F3 0F 2C C0 F3 0F 2C D1 F3 0F 2C CA F3 44 0F 2C C3 4C 8D 4D B0 41 89 01 41 89 51 04" };
static Target ShadowLayer{ "shadow layer",
    "48 83 C0 18 F3 0F 6F 00 F3 0F 7F 85 ? ? ? ? 48 8D 85 ? ? ? ? 0F 57 C0 F3 0F 7F 00 F3 0F 2C 85" };
static Target Overlay{ "overlay position",
    "56 48 83 EC 60 48 89 54 24 78 48 8B F1 33 C9 48 8D 54 24 30 0F 57 C0 F3 0F 7F 02 F3 0F 7F 42 10 48 89 4A 20" };
static Target LayoutPlace{ "layout position",
    "56 48 83 EC 20 48 89 54 24 38 4C 89 44 24 40 48 8B F1 48 8B 44 24 38 48 89 06 48 8B 44 24 40 48 89 46 08" };
static Target CameraView{ "camera view",
    "57 56 48 81 EC A8 03 00 00 0F 29 B4 24 90 03 00 00 0F 29 BC 24 80 03 00 00 44 0F 29 84 24 70 03 00 00" };
static Target ResetGame{ "start of the first screen",
    "41 57 41 56 41 54 57 56 55 53 48 83 EC 20 8B D9 41 8B F0 41 8B F9 84 D2 74 07 33 C9 E8" };
static Target StartupReset{ "startup call to the first screen",
    "33 C9 BA 01 00 00 00 45 33 C0 45 33 C9 E8 ? ? ? ? 48 8D 0D" };

// Size of whatever the game is drawing into right now, and its 16:9 area.
static Box g_target;
static Box g_area;
static BYTE* g_windowReturn;
static BYTE* g_textureReturn;
static BYTE* g_startupReturn;

static bool Differs(float a, float b)
{
    return fabsf(a - b) > 1.5f;
}

static Box AreaOf(float w, float h)
{
    if (w > h * NativeAspect)
    {
        float width = h * NativeAspect;
        return { (w - width) * 0.5f, 0, width, h };
    }
    float height = w / NativeAspect;
    return { 0, (h - height) * 0.5f, w, height };
}

static bool OtherShape()
{
    return g_target.w > 0 && (Differs(g_target.w, g_area.w) || Differs(g_target.h, g_area.h));
}

static BYTE* ReturnTo(const safetyhook::Context& ctx)
{
    return *(BYTE**)ctx.rsp;
}

static void OnPictureSetup(safetyhook::Context& ctx)
{
    BYTE* bars = (BYTE*)ctx.rcx + 0x155;
    if (*bars)
    {
        *bars = 0;
        Log("Black bars turned off, the picture now uses the whole window");
    }
}

static void OnFitShape(safetyhook::Context& ctx)
{
    BYTE* from = ReturnTo(ctx);
    if (from != g_windowReturn && from != g_textureReturn) return;
    float size[2];
    memcpy(size, &ctx.rdx, sizeof(size));
    g_target = { 0, 0, size[0], size[1] };
    g_area = AreaOf(size[0], size[1]);

    static float width, height;
    if (from == g_windowReturn && (width != size[0] || height != size[1]))
    {
        width = size[0];
        height = size[1];
        if (OtherShape())
        {
            Log("Window picture %.0fx%.0f (%.3f:1). The HUD and menus stay in the 16:9 area at %.0f,%.0f, %.0fx%.0f",
                width, height, width / height, g_area.x, g_area.y, g_area.w, g_area.h);
        }
        else
        {
            Log("Window picture %.0fx%.0f is 16:9, layout left alone", width, height);
        }
    }
}

static void OnPassArea(safetyhook::Context& ctx)
{
    Box* area = (Box*)ctx.rdx;
    if (!OtherShape() || Differs(area->x, g_area.x) || Differs(area->y, g_area.y)
        || Differs(area->w, g_area.w) || Differs(area->h, g_area.h)) return;
    *area = g_target;
}

static void OnWindowDraw(safetyhook::Context& ctx)
{
    if (!OtherShape()) return;
    ctx.xmm0.f32[0] = 0;
    ctx.xmm1.f32[0] = 0;
    ctx.xmm2.f32[0] = g_target.w;
    ctx.xmm3.f32[0] = g_target.h;
}

// The shadows are drawn to their own layer the shape of the window, then laid over the picture.
// The place for it is still in memory at the offset the code before this one stored it at.
static void OnShadowLayer(safetyhook::Context& ctx)
{
    if (OtherShape()) *(Box*)(ctx.rbp + *(int*)(ShadowLayer.at + 12)) = g_target;
}

// These are placed from the top left corner and sized by the full width, so move them back.
static void OnOverlay(safetyhook::Context& ctx)
{
    if (ctx.rdx != 0 || !OtherShape()) return;
    float corner[2] = { g_area.x, g_area.y };
    memcpy(&ctx.rdx, corner, sizeof(corner));
    ctx.xmm2.f32[0] *= g_area.w / g_target.w;
}

// Menus arrive here already fitted to the 16:9 area. The HUD in a fight still uses the full width.
static void OnLayoutPlace(safetyhook::Context& ctx)
{
    if (ctx.rdx != 0 || !OtherShape()) return;
    float scale[2];
    memcpy(scale, &ctx.r8, sizeof(scale));
    if (scale[0] != scale[1] || Differs(scale[0] * 1920.0f, g_target.w)) return;
    float corner[2] = { g_area.x, g_area.y };
    scale[0] = scale[1] = g_area.w / 1920.0f;
    memcpy(&ctx.rdx, corner, sizeof(corner));
    memcpy(&ctx.r8, scale, sizeof(scale));
}

// The camera keeps its height, which already shows more on a wider window. On a narrower one that
// would cut the sides, so keep the width of 16:9 and show more above and below.
static void OnCameraView(safetyhook::Context& ctx)
{
    float aspect = *(float*)(ctx.rsp + 0x28);
    float angle = ctx.xmm3.f32[0];
    if (!(aspect > 0.1f) || !(angle > 0.01f && angle < 3.1f)) return;
    float changed = angle;
    if (aspect < NativeAspect - 0.005f)
    {
        changed = 2.0f * atanf(tanf(angle * 0.5f) * NativeAspect / aspect);
        ctx.xmm3.f32[0] = changed;
    }

    static float lastAspect, lastAngle;
    if (fabsf(aspect - lastAspect) > 0.001f || fabsf(angle - lastAngle) > 0.001f)
    {
        lastAspect = aspect;
        lastAngle = angle;
        Log("Camera at %.3f:1, height %.2f degrees %s %.2f", aspect, angle * 57.29578f,
            changed == angle ? "left at" : "changed to", changed * 57.29578f);
    }
}

static void OnResetGame(safetyhook::Context& ctx)
{
    if (ReturnTo(ctx) != g_startupReturn) return;
    ctx.r9 = 1;
    Log("Startup logos and intro skipped, going to the title screen");
}

static NativeMidHook g_pictureSetup, g_fitShape, g_passArea, g_windowDraw, g_shadowLayer, g_overlay, g_layoutPlace, g_cameraView, g_resetGame;

static void InstallGameFeatures()
{
    if (Found(WindowArea)) g_windowReturn = WindowArea.at + 13;
    if (Found(TextureArea)) g_textureReturn = TextureArea.at + 13;
    if (Found(StartupReset)) g_startupReturn = StartupReset.at + 18;

    NativeMidChange fit{ g_fitShape, FitShape, 0, OnFitShape };
    NativeMidChange pass{ g_passArea, PassArea, 0, OnPassArea };
    NativeMidChange window{ g_windowDraw, WindowDraw, 23, OnWindowDraw };
    NativeMidChange shadow{ g_shadowLayer, ShadowLayer, 16, OnShadowLayer };
    NativeMidChange overlay{ g_overlay, Overlay, 0, OnOverlay };
    NativeMidChange layout{ g_layoutPlace, LayoutPlace, 0, OnLayoutPlace };
    NativeMidChange camera{ g_cameraView, CameraView, 0, OnCameraView };
    NativeMidChange setup{ g_pictureSetup, PictureSetup, 0, OnPictureSetup };
    // The bars go last, once everything that depends on them being gone is in place.
    InstallFeature("Full window picture", {
        Require("window area call", CallsTarget(WindowArea, 9, FitShape)),
        Require("texture area call", CallsTarget(TextureArea, 9, FitShape)),
        fit.Change(), pass.Change(), Inside(window), Inside(shadow), overlay.Change(), layout.Change(), camera.Change(), setup.Change() });

    NativeMidChange reset{ g_resetGame, ResetGame, 0, OnResetGame };
    InstallFeature("Startup skip", {
        Require("startup call", CallsTarget(StartupReset, 14, ResetGame)), reset.Change() });
}
