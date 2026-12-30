#pragma once
#include <intrin.h>

static Target finishView = { "final post-processing", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 30 48 8B D9 0F 29 74 24 20 48 81 C1 E0 16 00 00 E8 ? ? ? ? F3 0F 10 05 ? ? ? ? 33 F6 48 8B C8 0F 2F 40 20" };
static Target finishCall = { "player post-processing call", "48 8D 54 24 ? 48 8B CB E8 ? ? ? ? 45 8B F5 44 39 AF 88 00 00 00 7E ? 49 8B F5" };
static constexpr int FinishOperand = 9;
static const BYTE* afterPlayerCall;

// FSceneView holds a fresh blend of the camera and volume settings each frame.
// Check where the game passes that blend and where its own quality checks clear each float.
static constexpr int PostProcess = 0xDF0;
static constexpr int Fringe = PostProcess + 0x3A0;
static constexpr int Vignette = PostProcess + 0x590;

static bool LensLayout(const Target& target)
{
    if (!Found(target) || !ReadableImageRange(target.at - g_base, 0x1B9)) return false;
    const BYTE* code = target.at;
    auto operand = [code](int offset) {
        int value;
        memcpy(&value, code + offset, sizeof(value));
        return value;
    };
    return !memcmp(code + 0x1B2, "\x48\x8D\x93", 3) && operand(0x1B5) == PostProcess &&
        !memcmp(code + 0x85, "\x89\xB3", 2) && operand(0x87) == Fringe &&
        !memcmp(code + 0x15F, "\x89\xB3", 2) && operand(0x161) == Vignette;
}

static bool PlayerViewCall(const void* caller)
{
    return afterPlayerCall && caller == afterPlayerCall;
}

static void ApplyLensSettings(BYTE* view, bool disableFringe, bool disableVignette)
{
    if (!view || (uintptr_t(view) & 3)) return;
    float& fringe = At<float>(view, Fringe);
    float& vignette = At<float>(view, Vignette);
    if (!std::isfinite(fringe) || !std::isfinite(vignette)) return;
    const int state = int(disableFringe) | (int(disableVignette) << 1);
    static thread_local int last = -1;
    static thread_local bool sawFringe, sawVignette;
    if (state != last || (!sawFringe && fringe > 0) || (!sawVignette && vignette > 0))
    {
        Log("Player view: chromatic aberration %.3f (%s), vignette %.3f (%s).",
            fringe, disableFringe ? "removed" : "game", vignette, disableVignette ? "removed" : "game");
        sawFringe |= fringe > 0;
        sawVignette |= vignette > 0;
        last = state;
    }
    if (disableFringe) fringe = 0;
    if (disableVignette) vignette = 0;
}

// The other callers render separate views, including captures. Leave those alone.
static void (*finish)(BYTE*, void*);
static void Finish(BYTE* view, void* context)
{
    finish(view, context);
    if (!PlayerViewCall(_ReturnAddress())) return;
    // Keep settings live even when the separate projection hook is unavailable.
    settings.Read();
    StartShortcuts();
    ApplyLensSettings(view, settings.disableFringe, settings.disableVignette);
}

static bool InstallLensSettings(const char* name)
{
    const bool player = CallsTarget(finishCall, FinishOperand, finishView);
    const bool layout = LensLayout(finishView);
    if (player && layout) afterPlayerCall = finishCall.at + FinishOperand + 4;
    lensInstalled = InstallFeature(name, { Require("player post-processing call", player),
        Require("chromatic aberration and vignette fields", layout), Detour(finishView, &Finish, &finish) });
    return lensInstalled;
}
