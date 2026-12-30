#pragma once

static void TestConsole()
{
    using namespace Console;
    assert(!ready.load());
    Install(false);
    Ensure(nullptr);
    assert(!ready.load());
    for (int i = 0; i <= 17; ++i)
    {
        bool offline = i == 0 || i == 1 || i == 2 || i == 3 || i == 6 || i == 7 || i == 8 || i == 9 || i == 16;
        assert(Allowed(i, false) == offline && !Allowed(i, true));
    }
    assert(!Allowed(255, false));

    BYTE* savedBase = g_base;
    DWORD savedSize = g_imageSize;
    alignas(16) BYTE image[2048]{};
    g_base = image;
    g_imageSize = sizeof image;
    NativePattern caller{}, callee{};
    assert(!ParsePattern(Spawn, caller) && !ParsePattern(CanSpawn, callee));
    for (int n : { 16, 160 })
    {
        memset(image, 0, sizeof image);
        BYTE* a = image + n;
        BYTE* b = image + 448 - n;
        memcpy(a, caller.bytes, caller.length);
        memcpy(b, callee.bytes, callee.length);
        auto check = [&](BYTE* dest, int matches) {
            Target source = Spawn, target = CanSpawn;
            LONG rel = LONG(dest - (a + 20));
            memcpy(a + 16, &rel, 4);
            CountMatches(source, image, image + sizeof image);
            CountMatches(target, image, image + sizeof image);
            assert(Found(source) && source.at == a && target.matches == matches);
            assert(CallsTarget(source, 16, target) == (matches == 1 && dest == b));
        };
        check(b, 1);
        check(b + 1, 1);
        memcpy(image + 640, callee.bytes, callee.length);
        check(b, 2);
        *b = image[640] = 0;
        check(b, 0);
    }

    // Real array and FName layout. Keep one extra object to simulate a
    // replacement console and one extra viewport for a resize or map change.
    alignas(16) BYTE pool[10][0x600]{};
    ObjectItem items[10]{};
    Objects list{items, 10, 10};
    objects = &list;
    for (int i = 0; i < list.count; ++i)
    {
        items[i].object = pool[i];
        At<int>(pool[i], 0xC) = i;
    }
    BYTE* player = pool[0];
    BYTE* view = pool[1];
    BYTE* engine = pool[2];
    BYTE* type = pool[3];
    BYTE* created = pool[4];
    BYTE* other = pool[5];
    BYTE* replacement = pool[6];
    alignas(16) BYTE nameBuffer[0x408]{};
    BYTE* nameTable = nameBuffer;
    names = &nameTable;
    struct KeyName { BYTE header[16]; char value[32]; };
    KeyName strings[] = {{{},"Console"},{{},"LocalPlayer"},{{},"GameViewportClient"},{{},"Engine"}};
    BYTE* entries[4]{};
    for (int i = 0; i < 4; ++i) entries[i] = reinterpret_cast<BYTE*>(&strings[i]);
    At<BYTE**>(nameBuffer, 0) = entries;
    At<int>(nameBuffer, 0x400) = 4;
    At<int>(nameBuffer, 0x404) = 1;
    assert(!Name(-1) && !Name(4) && !Name(0x200000));
    At<BYTE*>(player, 0x10) = pool[7];
    At<BYTE*>(view, 0x10) = pool[8];
    At<BYTE*>(engine, 0x10) = pool[9];
    for (int i = 7; i <= 9; ++i) At<int>(pool[i], 0x18) = i - 6;
    At<BYTE*>(player, 0x58) = view;
    At<BYTE*>(view, 0x20) = engine;
    At<BYTE*>(engine, 0xD0) = type;
    At<BYTE*>(engine, 0x5D8) = view;
    At<BYTE*>(created, 0x10) = type;
    At<BYTE*>(created, 0x20) = view;
    BYTE*& slot = At<BYTE*>(view, 0x38);
    At<BYTE*>(view, 0) = image;
    Target saved = ViewportReset;
    ViewportReset.at = image + 1280;
    static BYTE* result;
    static int runs;
    result = created;
    SpawnFn spawn = [](BYTE*, BYTE*) { ++runs; return result; };
    Attachment a{};
    a.Update(player, true, spawn);
    assert(!slot && !runs);
    At<BYTE*>(image, 0x250) = ViewportReset.at;
    a.Update(player, false, spawn);
    items[1].flags = 0x20000000;
    a.Update(player, true, spawn);
    items[1].flags = 0;
    At<BYTE*>(engine, 0x5D8) = replacement;
    a.Update(player, true, spawn);
    assert(!slot && !runs);
    At<BYTE*>(engine, 0x5D8) = view;
    a.Update(player, true, spawn);
    a.Update(player, true, spawn);
    assert(slot == created && runs == 1);
    a.Update(player, false, spawn);
    assert(!slot);
    a.Update(player, true, spawn);
    slot = other;
    a.Update(player, false, spawn);
    a.Update(player, true, spawn);
    assert(slot == other && runs == 2);
    slot = nullptr;
    At<BYTE*>(created, 0x20) = other;
    a.Update(player, true, spawn);
    a.Update(player, true, spawn);
    assert(!slot && runs == 3);
    memcpy(replacement, view, 0x40);
    At<int>(replacement, 0xC) = 6;
    At<BYTE*>(engine, 0x5D8) = At<BYTE*>(player, 0x58) = At<BYTE*>(created, 0x20) = replacement;
    a.Update(player, true, spawn);
    assert(At<BYTE*>(replacement, 0x38) == created && !slot && runs == 4);
    ViewportReset = saved;
    g_base = savedBase;
    g_imageSize = savedSize;
    objects = nullptr;
    names = nullptr;
    puts("Unreal console: call targets, ownership, offline modes and viewport changes passed");
}
