#pragma once

static void CheckPostProcessingLayout()
{
    namespace p = PostProcessing;
    BYTE image[1024] = {};
    BYTE* oldBase = g_base;
    DWORD oldSize = g_imageSize;
    g_base = image;
    g_imageSize = sizeof image;
    for (bool reverse : {false, true})
    {
        memset(image, 0, sizeof image);
        BYTE* from = image + (reverse ? 896 : 16);
        BYTE* to = image + (reverse ? 48 : 256);
        auto put = [](BYTE* place, const Target& target) {
            NativePattern pattern;
            assert(!ParsePattern(target, pattern));
            memcpy(place, pattern.bytes, pattern.length);
        };
        put(from, p::PlayerCall);
        put(to, p::FinishView);
        memcpy(to + 0xB0, "\x89\xBB\x14\x0D\0\0", 6);
        memcpy(to + 0xFF, "\x89\xBB\xA8\x0E\0\0", 6);
        memcpy(to + 0x1DE, "\x48\x8D\x93\x10\x0B\0\0", 7);
        auto check = [&](BYTE* destination, int matches, bool layout) {
            LONG delta = LONG(destination - (from + 13));
            memcpy(from + 9, &delta, sizeof delta);
            Target call = p::PlayerCall, finalizer = p::FinishView;
            CountMatches(call, image, image + sizeof image);
            CountMatches(finalizer, image, image + sizeof image);
            assert(Found(call) && call.at == from && finalizer.matches == matches);
            assert(CallsTarget(call, p::CallOperand, finalizer) == (matches == 1 && destination == to));
            assert(p::Layout(finalizer) == layout);
        };
        check(to, 1, true);
        check(to + 1, 1, true);
        for (int off : {0xB0, 0xB2, 0xFF, 0x101, 0x1DE, 0x1E1})
        {
            to[off] ^= 1;
            check(to, 1, false);
            to[off] ^= 1;
        }
        put(image + 960, p::FinishView);
        check(to, 2, false);
        *to = image[960] = 0;
        check(to, 0, false);
    }
    g_base = oldBase;
    g_imageSize = oldSize;
}

static void CheckPostProcessing()
{
    namespace p = PostProcessing;
    CheckPostProcessingLayout();
    char temp[MAX_PATH];
    DWORD length = GetTempPathA(MAX_PATH, temp);
    assert(length && length < MAX_PATH && GetTempFileNameA(temp, "mvc", 0, walkIni));
    BYTE player, capture;
    p::afterPlayerCall = &player;
    alignas(16) BYTE view[0x11D0], expected[sizeof view];
    auto frame = [&](unsigned mask, float fringe, float vignette) {
        p::ReadSettings();
        assert(p::removals.load() == mask);
        memset(view, 0xC7, sizeof view);
        memcpy(view + 0xD14, &fringe, sizeof fringe);
        memcpy(view + 0xEA8, &vignette, sizeof vignette);
        memcpy(expected, view, sizeof view);
        p::Apply(nullptr, &player);
        p::Apply(view + 1, &player);
        p::Apply(view, &capture);
        assert(!memcmp(expected, view, sizeof view));
        if ((mask & 1) && std::isfinite(fringe)) memset(expected + 0xD14, 0, 4);
        if ((mask & 2) && std::isfinite(vignette)) memset(expected + 0xEA8, 0, 4);
        p::Apply(view, &player);
        assert(!memcmp(expected, view, sizeof view));
    };
    auto change = [](const char* key, const char* value) {
        assert(WritePrivateProfileStringA("Post-Processing", key, value, walkIni));
    };
    frame(3, 1.f, .6f);
    change("DisableChromaticAberration", "0");
    frame(2, 2.f, .4f);
    change("DisableVignette", "0");
    frame(0, 3.f, .2f);
    change("DisableChromaticAberration", "1");
    frame(1, .5f, .1f);
    change("DisableVignette", nullptr);
    frame(3, NAN, .3f);
    frame(3, 1.f, NAN);
    change("DisableVignette", "1");
    frame(3, 2.f, .4f);
    p::afterPlayerCall = nullptr;
    assert(DeleteFileA(walkIni));
    walkIni[0] = 0;
    puts("Post-processing: player view, live switches, missing keys, field layout and call targets passed");
}
