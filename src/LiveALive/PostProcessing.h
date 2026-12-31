#pragma once
#include <intrin.h>
#include <cmath>

namespace PostProcessing
{
static Target finish = { "final post-processing",
    "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 83 EC 30 48 8B D9 0F 29 74 24 ? "
    "48 81 C1 ? ? ? ? E8 ? ? ? ? F3 0F 10 05 ? ? ? ? 33 F6 48 8B C8 0F 2F 40 20" };
static Target player = { "player post-processing call",
    "48 8D 54 24 ? 48 8B CB E8 ? ? ? ? 45 8B F5 44 39 AF 90 00 00 00 7E ? 49 8B F5" };
static constexpr int callOperand = 9;
static const BYTE* afterPlayer;

// UE blends the volumes and camera into a fresh FPostProcessSettings on each view.
// Check the blend pointer and both quality overrides before using the SDK fields.
static constexpr int blend = 0xe70;
static constexpr int fringe = blend + 0x214;
static constexpr int vignette = blend + 0x400;

static bool Layout(const Target& target)
{
    if (!Found(target) || !ReadableImageRange(target.at - g_base, 0x18c)) return false;
    auto field = [&](int pos, int value) {
        return !memcmp(target.at + pos, &value, sizeof(value));
    };
    return !memcmp(target.at + 0x185, "\x48\x8d\x93", 3) && field(0x188, blend) &&
        !memcmp(target.at + 0x85, "\x89\xb3", 2) && field(0x87, fringe) &&
        !memcmp(target.at + 0xd3, "\x89\xb3", 2) && field(0xd5, vignette);
}

static void Apply(BYTE* view, bool removeFringe, bool removeVignette)
{
    if (!view || (uintptr_t(view) & 15)) return;
    float& colour = *reinterpret_cast<float*>(view + fringe);
    float& corners = *reinterpret_cast<float*>(view + vignette);
    if (!std::isfinite(colour) || !std::isfinite(corners)) return;
    static thread_local int previous = -1;
    static thread_local bool sawColour, sawCorners;
    const int state = int(removeFringe) | (int(removeVignette) << 1);
    const float originalColour = colour, originalCorners = corners;
    if (removeFringe) colour = 0;
    if (removeVignette) corners = 0;
    if (previous != state || (!sawColour && originalColour > 0) || (!sawCorners && originalCorners > 0))
    {
        Log("Player view: chromatic aberration %.3f -> %.3f (remove %d), vignette %.3f -> %.3f (remove %d).",
            originalColour, colour, int(removeFringe), originalCorners, corners, int(removeVignette));
        previous = state;
        sawColour |= originalColour > 0;
        sawCorners |= originalCorners > 0;
    }
}

static void (*original)(BYTE*, void*);
static void Finish(BYTE* view, void* context)
{
    original(view, context);
    // The other callers render captures and offscreen views.
    if (!afterPlayer || _ReturnAddress() != afterPlayer) return;
    settings.Read();
    Apply(view, settings.removeFringe, settings.removeVignette);
}

static void Install()
{
    const bool linked = CallsTarget(player, callOperand, finish);
    const bool layout = Layout(finish);
    if (linked && layout) afterPlayer = player.at + callOperand + 4;
    InstallFeature("Player post-processing", {
        Require("player view call", linked), Require("lens settings layout", layout),
        Detour(finish, &Finish, &original) });
}
}
