// Exercise the player hook without installing it or starting LIVE A LIVE.
#include <MinHook.h>
#include <NativeFix.h>
#include <cassert>
#include "../Controls.h"
#include "../PostProcessing.h"

namespace lens = PostProcessing;

static void CheckLayout()
{
    // Independent fixtures for both signatures and the three instructions that use the layout.
    static const BYTE call[] = {
        0x48,0x8d,0x54,0x24,0x40,0x48,0x8b,0xcb,0xe8,0,0,0,0,0x45,0x8b,0xf5,
        0x44,0x39,0xaf,0x90,0,0,0,0x7e,0x32,0x49,0x8b,0xf5 };
    static const BYTE prologue[] = {
        0x48,0x89,0x5c,0x24,8,0x48,0x89,0x6c,0x24,16,0x48,0x89,0x74,0x24,24,
        0x57,0x48,0x83,0xec,0x30,0x48,0x8b,0xd9,0x0f,0x29,0x74,0x24,0x20,
        0x48,0x81,0xc1,0x70,0x0e,0,0,0xe8,1,2,3,4,0xf3,0x0f,0x10,5,5,6,7,8,
        0x33,0xf6,0x48,0x8b,0xc8,0x0f,0x2f,0x40,0x20 };
    for (bool reverse : {false, true})
    {
        BYTE image[1024]{};
        g_base = image;
        g_imageSize = sizeof image;
        BYTE* from = image + (reverse ? 800 : 16);
        BYTE* to = image + (reverse ? 32 : 256);
        memcpy(from, call, sizeof call);
        memcpy(to, prologue, sizeof prologue);
        memcpy(to + 0x85, "\x89\xb3\x84\x10\0\0", 6);
        memcpy(to + 0xd3, "\x89\xb3\x70\x12\0\0", 6);
        memcpy(to + 0x185, "\x48\x8d\x93\x70\x0e\0\0", 7);
        auto check = [&](BYTE* destination, int calls, int finishes, bool layout) {
            LONG delta = LONG(destination - (from + 13));
            memcpy(from + 9, &delta, sizeof delta);
            Target player = lens::player, finish = lens::finish;
            CountMatches(player, image, image + sizeof image);
            CountMatches(finish, image, image + sizeof image);
            assert(player.matches == calls && finish.matches == finishes);
            assert(CallsTarget(player, lens::callOperand, finish) ==
                (calls == 1 && finishes == 1 && destination == to));
            assert(lens::Layout(finish) == layout);
        };
        check(to, 1, 1, true);
        check(to + 1, 1, 1, true);
        for (int offset : {0x85, 0x87, 0xd3, 0xd5, 0x185, 0x188})
        {
            to[offset] ^= 1;
            check(to, 1, 1, false);
            to[offset] ^= 1;
        }
        g_imageSize = DWORD(to - image + 0x18b);
        Target truncated = lens::finish;
        CountMatches(truncated, image, image + g_imageSize);
        assert(Found(truncated) && !lens::Layout(truncated));
        g_imageSize = sizeof image;
        memcpy(image + 896, call, sizeof call);
        check(to, 2, 1, true);
        image[896] = *from = 0;
        check(to, 0, 1, true);
        *from = call[0];
        memcpy(image + 896, prologue, sizeof prologue);
        check(to, 1, 2, false);
        image[896] = *to = 0;
        check(to, 1, 0, false);
    }
    g_base = nullptr;
    g_imageSize = 0;
}

alignas(16) static BYTE view[0x1300], game[sizeof view];
static int calls;

static void Finalize(BYTE* output, void* context)
{
    assert(output == view && context == game);
    memcpy(output, game, sizeof game);
    ++calls;
}

// Learn the actual return address of one call site, leaving other views unregistered.
static void RememberCaller(BYTE*, void*) { lens::afterPlayer = (BYTE*)_ReturnAddress(); }
static void (*volatile callback)(BYTE*, void*);
static volatile int returns;
__declspec(noinline) static void Player()
{
    callback(view, game);
    ++returns; // Prevent a tail call.
}

static void Frame(unsigned mask, float colour, float corners)
{
    settings.Read(true);
    assert(settings.removeFringe == bool(mask & 1));
    assert(settings.removeVignette == bool(mask & 2));
    memset(game, 0xc7, sizeof game);
    memcpy(game + 0x1084, &colour, sizeof colour);
    memcpy(game + 0x1270, &corners, sizeof corners);
    BYTE expected[sizeof game];
    memcpy(expected, game, sizeof game);
    calls = 0;
    lens::Finish(view, game); // An offscreen capture.
    assert(calls == 1 && !memcmp(view, expected, sizeof view));
    lens::Apply(nullptr, true, true);
    lens::Apply(view + 1, true, true);
    assert(!memcmp(view, expected, sizeof view));
    if (std::isfinite(colour) && std::isfinite(corners))
    {
        if (mask & 1) memset(expected + 0x1084, 0, 4);
        if (mask & 2) memset(expected + 0x1270, 0, 4);
    }
    Player();
    assert(calls == 2 && !memcmp(view, expected, sizeof view));
}

int main()
{
    CheckLayout();
    lens::original = Finalize;
    callback = RememberCaller;
    Player();
    callback = lens::Finish;
    DWORD length = GetFullPathNameW(L"Lens.ini", MAX_PATH, ini, nullptr);
    assert(length && length < MAX_PATH && GetFileAttributesW(ini) != INVALID_FILE_ATTRIBUTES);
    const auto section = L"04. Post-Processing";
    const auto colour = L"DisableChromaticAberration", corners = L"DisableVignette";
    for (auto key : {colour, corners}) assert(GetPrivateProfileIntW(section, key, 0, ini) == 1);
    auto change = [&](const wchar_t* key, const wchar_t* value) {
        assert(WritePrivateProfileStringW(section, key, value, ini));
    };
    Frame(3, 1.f, .6f);
    change(colour, L"0");
    Frame(2, 2.f, .4f);
    change(corners, L"0");
    Frame(0, 3.f, .2f);
    change(colour, L"1");
    Frame(1, .5f, .1f);
    change(corners, nullptr);
    Frame(3, 2.f, .3f);
    change(colour, L"0");
    Frame(2, 1.f, .7f);
    change(colour, nullptr);
    Frame(3, 1.f, .5f);
    for (float bad : {NAN, INFINITY, -INFINITY})
    {
        Frame(3, bad, .5f);
        Frame(3, 1.f, bad);
    }
    puts("LIVE A LIVE lens checks passed: signatures, layout, call targets, player view, switches and invalid values.");
}
