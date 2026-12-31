#pragma once

static Target finishView = { "final post-processing", "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 83 EC 30 48 8B D9 0F 29 74 24 20 48 81 C1 ? ? ? ? E8 ? ? ? ? F3 0F 10 05 ? ? ? ? 33 F6 48 8B C8 0F 2F 40 20" };
static Target finishCall = { "player post-processing call", "48 8D 54 24 ? 48 8B CB E8 ? ? ? ? 45 8B F5 44 39 AF ? ? 00 00 7E ? 49 8B F5" };
static constexpr int FinishOperand = 9;
static const void* afterFinish;
static int fringeAt, vignetteAt;

// The game's own quality checks clear both effects here, so the places they are kept can be read from that code.
static bool FindLensFields()
{
    if (!Found(finishView) || !ReadableImageRange(finishView.at - g_base, 0x1B9)) return false;
    const BYTE* code = finishView.at;
    auto operand = [code](int offset)
    {
        int value;
        memcpy(&value, code + offset, sizeof(value));
        return value;
    };
    if (memcmp(code + 0x85, "\x89\xB3", 2) || memcmp(code + 0x15F, "\x89\xB3", 2) ||
        memcmp(code + 0x1B2, "\x48\x8D\x93", 3)) return false;
    const int block = operand(0x1B5);
    fringeAt = operand(0x87);
    vignetteAt = operand(0x161);
    return fringeAt == block + 0x214 && vignetteAt == block + 0x4C0;
}

static void ApplyLensSettings(BYTE* view)
{
    float& fringe = At<float>(view, fringeAt);
    float& vignette = At<float>(view, vignetteAt);
    if (!std::isfinite(fringe) || !std::isfinite(vignette)) return;
    const bool noFringe = settings.disableFringe, noVignette = settings.disableVignette;
    static thread_local int last = -1;
    static thread_local float lastFringe = -1, lastVignette = -1;
    const int state = int(noFringe) | (int(noVignette) << 1);
    if (state != last || fabsf(fringe - lastFringe) > .05f || fabsf(vignette - lastVignette) > .05f)
    {
        Log("Player view: chromatic aberration %.2f %s, vignette %.2f %s.", fringe, noFringe ? "removed" : "kept",
            vignette, noVignette ? "removed" : "kept");
        last = state;
        lastFringe = fringe;
        lastVignette = vignette;
    }
    if (noFringe) fringe = 0;
    if (noVignette) vignette = 0;
}

// Captures and views inside menus are finished here too. Only the player's own view is changed.
static void (*finish)(BYTE*, void*);
static void Finish(BYTE* view, void* options)
{
    finish(view, options);
    if (_ReturnAddress() != afterFinish) return;
    settings.Read();
    ApplyLensSettings(view);
}

static bool InstallLens(const char* name)
{
    const bool player = CallsTarget(finishCall, FinishOperand, finishView);
    if (player) afterFinish = finishCall.at + FinishOperand + 4;
    return InstallFeature(name, { Require("player post-processing call", player),
        Require("chromatic aberration and vignette fields", FindLensFields()), Detour(finishView, &Finish, &finish) });
}
