// Compile as a standalone x64 executable with the same includes and MinHook as the fix.
#include <cassert>
#include "../dllmain.cpp"

static void Cycle(bool menu, int width, int height, std::initializer_list<int> expected)
{
    int current = 0;
    for (int next : expected)
    {
        assert(NextAspect(menu, current, width, height) == next);
        current = next;
    }
    assert(current == 0);
}

static void CheckCall(int caller, int camera, bool redirect)
{
    BYTE image[512]{};
    g_base = image;
    g_imageSize = sizeof(image);
    Target source = viewCall, destination = projection;
    NativePattern a, b;
    assert(!ParsePattern(source, a) && !ParsePattern(destination, b));
    assert(!CallsTarget(source, ProjectionOperand, destination));
    memcpy(image + caller, a.bytes, a.length);
    memcpy(image + camera, b.bytes, b.length);
    const int delta = camera + int(redirect) - (caller + ProjectionOperand + 4);
    memcpy(image + caller + ProjectionOperand, &delta, sizeof(delta));
    CountMatches(source, image, image + 400);
    CountMatches(destination, image, image + sizeof(image));
    assert(Found(source) && Found(destination));
    assert(CallsTarget(source, ProjectionOperand, destination) == !redirect);
    memcpy(image + 400, image + caller, a.length);
    CountMatches(source, image + 400, image + sizeof(image));
    assert(!Found(source) && !CallsTarget(source, ProjectionOperand, destination));
    g_base = nullptr;
}

int main()
{
    Cycle(true, 3200, 600, { 2, 3, 0 });
    Cycle(true, 3200, 900, { 2, 3, 0 });
    Cycle(true, 3198, 900, { 1, 2, 0 });
    Cycle(false, 3200, 600, { 1, 2, 3, 0 });
    Cycle(false, 3200, 900, { 1, 2, 0 });
    for (bool menu : { false, true })
    {
        Cycle(menu, 1920, 1080, { 0 });
        Cycle(menu, 1920, 1200, { 0 });
        assert(NextAspect(menu, 3, 2560, 1080) == 1);
    }
    assert(Settings::InsetForChoice(true, 0, 3200, 900) == 800);
    assert(Settings::InsetForChoice(true, 0, 3198, 900) == 0);
    assert(Settings::InsetForChoice(true, 3, 3200, 900) == 0);
    CheckCall(32, 256, false);
    CheckCall(320, 128, false);
    CheckCall(320, 128, true);
    puts("Midnight Suns aspect cycles and projection call passed.");
}
