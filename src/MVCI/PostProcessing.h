#pragma once
#include <atomic>
#include <intrin.h>

namespace PostProcessing
{
static Target FinishView = { "final post-processing", "48 89 5C 24 ? 48 89 6C 24 ? 56 57 41 54 41 56 41 57 48 81 EC ? ? ? ? 8B A9 ? ? ? ? 48 8B D9 0F 29 74 24 ? 33 FF 0F 29 7C 24 ? 48 81 C1 90 11 00 00" };
static Target PlayerCall = { "player post-processing call", "48 8D 54 24 ? 48 8B CE E8 ? ? ? ? 39 9F 90 00 00 00 7E ? 4C 8B F3" };
static constexpr int CallOperand = 9;
static const BYTE* afterPlayerCall;

// FSceneView owns a new blend of camera and volume settings each frame.
// Check where MVCI passes the blend, then the two stores controlled by
// r.SceneColorFringeQuality and the tonemapper quality level.
static constexpr int Blend = 0xB10;
static constexpr int Fringe = Blend + 0x204;
static constexpr int Vignette = Blend + 0x398;

static bool Layout(const Target& target)
{
    if (!Found(target) || !ReadableImageRange(target.at - g_base, 0x1E5)) return false;
    const BYTE* code = target.at;
    auto offset = [code](int i) {
        int value;
        memcpy(&value, code + i, sizeof value);
        return value;
    };
    return !memcmp(code + 0x1DE, "\x48\x8D\x93", 3) && offset(0x1E1) == Blend &&
        !memcmp(code + 0xB0, "\x89\xBB", 2) && offset(0xB2) == Fringe &&
        !memcmp(code + 0xFF, "\x89\xBB", 2) && offset(0x101) == Vignette;
}

enum : unsigned { RemoveFringe = 1, RemoveVignette = 2 };
static std::atomic<unsigned> removals{RemoveFringe | RemoveVignette};

static void ReadSettings()
{
    const char* section = "Post-Processing";
    unsigned fringe = GetPrivateProfileIntA(section, "DisableChromaticAberration", 1, walkIni) != 0;
    unsigned vignette = GetPrivateProfileIntA(section, "DisableVignette", 1, walkIni) != 0;
    unsigned value = fringe * RemoveFringe | vignette * RemoveVignette;
    static bool first = true;
    if (removals.exchange(value) != value || first)
    {
        Log("Post-processing: DisableChromaticAberration=%u, DisableVignette=%u", fringe, vignette);
        first = false;
    }
}

static void Apply(BYTE* view, const void* caller)
{
    // Other views, including scene captures, use the same finalizer.
    if (!afterPlayerCall || caller != afterPlayerCall || !view || (uintptr_t(view) & 15)) return;
    float& fringe = *reinterpret_cast<float*>(view + Fringe);
    float& vignette = *reinterpret_cast<float*>(view + Vignette);
    const unsigned flags = removals.load();
    const bool removeFringe = (flags & RemoveFringe) && std::isfinite(fringe);
    const bool removeVignette = (flags & RemoveVignette) && std::isfinite(vignette);
    static thread_local int previous = -1;
    static thread_local bool sawFringe, sawVignette;
    if (previous != int(flags) || (!sawFringe && fringe > 0) || (!sawVignette && vignette > 0))
    {
        Log("Player view: chromatic aberration %.3f (%s), vignette %.3f (%s)", fringe,
            removeFringe ? "removed" : "game", vignette, removeVignette ? "removed" : "game");
        previous = int(flags);
        sawFringe |= fringe > 0;
        sawVignette |= vignette > 0;
    }
    if (removeFringe) fringe = 0.f;
    if (removeVignette) vignette = 0.f;
}

static void (*finish)(BYTE*, void*);
static void Finish(BYTE* view, void* context)
{
    finish(view, context);
    Apply(view, _ReturnAddress());
}

static void Install()
{
    bool player = CallsTarget(PlayerCall, CallOperand, FinishView);
    if (player) afterPlayerCall = PlayerCall.at + CallOperand + 4;
    InstallFeature("Post-processing", {
        Require("player view", player), Require("chromatic aberration and vignette fields", Layout(FinishView)),
        Detour(FinishView, &Finish, &finish)
    });
}
}
