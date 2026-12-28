#pragma once

static void CheckHudAnchor()
{
    auto base = g_base;
    Section text = g_text, data = g_data, names = g_rdata, functions = g_functions;
    alignas(16) uint8_t image[1024]{};
    g_base = image;
    g_text = { image + 128, 640 };
    g_data = { image + 768, 64 };
    g_rdata = { image + 832, 128 };
    auto entries = (RUNTIME_FUNCTION*)(image + 960);
    entries[0] = { 128, 512, 0 };
    entries[1] = { 512, 768, 0 };
    g_functions = { (uint8_t*)entries, 2 * sizeof(*entries) };
    auto code = g_text.start;
    auto records = (uintptr_t*)g_data.start;
    auto strings = (char*)g_rdata.start;
    strcpy_s(strings + 1, 48, "gml_Object_SCREEN_Draw_64");
    strcpy_s(strings + 56, 48, "gml_Script_UpdateUICounter");
    records[0] = (uintptr_t)(strings + 1);
    records[1] = (uintptr_t)code;
    records[2] = (uintptr_t)(strings + 56);
    records[3] = (uintptr_t)(image + 512);

    auto write = [](uint8_t* p, int32_t v) { memcpy(p, &v, 4); };
    auto local = [&](uint8_t* p, int32_t slot)
    {
        memcpy(p, "\xC7\x85\0\0\0\0\xFF\xFF\xFF\0\x48\xC7\x85\0\0\0\0\0\0\0\0", 21);
        write(p + 2, slot + 12);
        write(p + 13, slot);
    };
    auto call = [&](uint8_t* p, int rva)
    {
        *p = 0xE8;
        write(p + 1, int32_t((image + rva) - (p + 5)));
    };
    auto store = [&](uint8_t* p, int32_t slot)
    {
        memcpy(p, "\x4C\x89\xE9\x48\x8D\x95", 6);
        write(p + 6, 0x330);
        call(p + 10, 592);
        memcpy(p + 15, "\x48\x8D\x8D", 3);
        write(p + 18, slot);
        memcpy(p + 22, "\x4C\x89\xEA", 3);
        call(p + 25, 640);
    };
    auto expect = [&](int32_t slot)
    {
        int32_t x = -1;
        CHECK(ResolveHudAnchor(x) == (slot ? code + 239 : nullptr));
        CHECK(x == slot);
    };

    memset(code, 0x90, g_text.size);
    memcpy(code, "\x55\xB8\0\x08\0\0", 6);
    call(code + 6, 704);
    memcpy(code + 11, "\x48\x29\xC4\x48\x8D\xAC\x24\x80\0\0\0", 11);
    local(code + 24, 0x110);
    local(code + 48, 0x160);
    store(code + 80, 0x110);    // Similar draw before the HUD
    call(code + 112, 512);
    store(code + 128, 0x110);
    store(code + 176, 0x110);
    store(code + 224, 0x160);
    call(code + 304, 512);
    store(code + 320, 0x160);   // Similar draw after the HUD
    expect(0x110);
    local(code + 24, 0x1A8);
    store(code + 128, 0x1A8);
    expect(0);                  // Player two still writes the old slot
    store(code + 176, 0x1A8);
    expect(0x1A8);
    write(code + 2, 0x200);     // Slot outside the reserved stack
    expect(0);
    write(code + 2, 0x800);
    code[24 + 6] = 0;
    expect(0);                  // Unverified local
    code[24 + 6] = 0xFF;
    store(code + 256, 0x1A8);
    expect(0);                  // Ambiguous
    memset(code + 256, 0x90, 30);
    call(code + 249, 648);
    expect(0);                  // Different assignment helper
    call(code + 249, 640);
    memcpy(code + 215, "\xEB\x19", 2);
    expect(0);                  // Branch into displaced code
    memset(code + 215, 0x90, 2);
    entries[0].EndAddress = 128 + 306;
    expect(0);                  // Truncated second counter call
    entries[0].EndAddress = 512;
    expect(0x1A8);
    records[4] = records[0];
    records[5] = records[1];
    expect(0);                  // Duplicate event binding
    g_base = base;
    g_text = text;
    g_data = data;
    g_rdata = names;
    g_functions = functions;
    puts("PASS HUD anchor selection, changed player slots, helper, frame, branch and event bounds");
}
