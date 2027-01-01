// Compile as a standalone x64 executable with the same includes and MinHook as the fix.
#include <cassert>
#include "../dllmain.cpp"

static void Cycle(int width, int height, std::initializer_list<int> expected)
{
    int current = 0;
    for (int next : expected)
    {
        assert(NextAspect(current, width, height) == next);
        current = next;
    }
    assert(current == 0);
}

static void CheckCall(Target source, int operand, Target destination, int caller, int camera, bool redirect)
{
    BYTE image[512]{};
    g_base = image;
    g_imageSize = sizeof(image);
    NativePattern a, b;
    assert(!ParsePattern(source, a) && !ParsePattern(destination, b));
    assert(!CallsTarget(source, operand, destination));
    memcpy(image + caller, a.bytes, a.length);
    memcpy(image + camera, b.bytes, b.length);
    const int delta = camera + int(redirect) - (caller + operand + 4);
    memcpy(image + caller + operand, &delta, sizeof(delta));
    CountMatches(source, image, image + 400);
    CountMatches(destination, image, image + sizeof(image));
    assert(Found(source) && Found(destination));
    assert(CallsTarget(source, operand, destination) == !redirect);
    memcpy(image + 400, image + caller, a.length);
    CountMatches(source, image + 400, image + sizeof(image));
    assert(!Found(source) && !CallsTarget(source, operand, destination));
    g_base = nullptr;
}

static void CheckLensSettings()
{
    BYTE code[0x1B9]{};
    g_base = code;
    g_imageSize = sizeof(code);
    Target end = finishView;
    end.at = code;
    end.matches = 1;
    memcpy(code + 0x1B2, "\x48\x8D\x93\xF0\x0D\0\0", 7);
    memcpy(code + 0x85, "\x89\xB3\x90\x11\0\0", 6);
    memcpy(code + 0x15F, "\x89\xB3\x80\x13\0\0", 6);
    assert(LensLayout(end));
    for (int byte : { 0x85, 0x87, 0x161, 0x1B5 })
    {
        code[byte] ^= 1;
        assert(!LensLayout(end));
        code[byte] ^= 1;
    }
    --g_imageSize;
    assert(!LensLayout(end));
    g_base = nullptr;

    alignas(16) BYTE view[0x1400]{}, expected[0x1400]{};
    assert(!PlayerViewCall(nullptr));
    afterPlayerCall = code;
    assert(PlayerViewCall(code) && !PlayerViewCall(code + 1));
    for (int flags : { 0, 1, 3, 2, 0 })
    {
        // Each new frame starts with the game's own values.
        At<float>(view, 0x1190) = 2.5f;
        At<float>(view, 0x1194) = .1f;
        At<float>(view, 0x1380) = .4f;
        memcpy(expected, view, sizeof(view));
        ApplyLensSettings(view + 1, true, true);
        assert(!memcmp(expected, view, sizeof(view)));
        if (flags & 1) At<float>(expected, 0x1190) = 0;
        if (flags & 2) At<float>(expected, 0x1380) = 0;
        ApplyLensSettings(view, (flags & 1) != 0, (flags & 2) != 0);
        assert(!memcmp(expected, view, sizeof(view)));
    }
    afterPlayerCall = nullptr;
}

int main()
{
    assert(settings.enableConsole && settings.disableFringe && settings.disableVignette);
    for (float limit : { 0.f, 30.f, 60.f, 120.f, 144.f }) assert(WithoutHiddenLimit(limit) == limit);
    assert(WithoutHiddenLimit(200) == 0);
    alignas(8) BYTE function[0xE0]{};
    At<unsigned>(function, 0xB0) = 0x2400;
    At<BYTE>(function, 0xB4) = 3;
    At<WORD>(function, 0xB6) = 24;
    At<WORD>(function, 0xB8) = 16;
    assert(SpawnSignature(function));
    for (int offset : { 0xB1, 0xB4, 0xB6, 0xB8 })
    {
        function[offset] ^= 4;
        assert(!SpawnSignature(function));
        function[offset] ^= 4;
    }
    Cycle(3198, 900, { 1, 2, 0 });
    Cycle(3200, 600, { 1, 2, 3, 0 });
    Cycle(3200, 900, { 1, 2, 0 });
    Cycle(1920, 1080, { 0 });
    Cycle(1920, 1200, { 0 });
    assert(NextAspect(3, 2560, 1080) == 1);
    screenWidth = 3200;
    screenHeight = 900;
    assert(settings.Inset(true) == 800 && settings.Inset(false) == 800);
    settings.ui = 0;
    assert(settings.Inset(true) == 0 && settings.Inset(false) == 800);
    settings.hud = 0;
    for (int width : {3198, 3200, 4800, 3198})
    {
        screenWidth = width;
        assert(settings.Inset(true) == 0 && settings.Inset(false) == 0);
    }
    assert(Settings::InsetForChoice(3, 3200, 900) == 0);
    for (bool redirect : { false, true })
    {
        CheckCall(viewCall, ProjectionOperand, projection, 32, 256, redirect);
        CheckCall(viewCall, ProjectionOperand, projection, 320, 128, redirect);
        CheckCall(finishCall, FinishOperand, finishView, 32, 256, redirect);
        CheckCall(finishCall, FinishOperand, finishView, 320, 128, redirect);
    }
    CheckLensSettings();
    puts("Midnight Suns aspect cycles, player calls, frame limit, lens settings and console checks passed.");
}
