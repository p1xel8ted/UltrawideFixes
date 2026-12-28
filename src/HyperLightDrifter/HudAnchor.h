#pragma once
#include <cstddef>

// SCREEN Draw GUI computes each player's HUD origin once. Between the first
// two UpdateUICounter calls it assigns X, replaces X for player two and then
// assigns Y. At the Y assignment R13 holds the source RValue and X is final.
// This leaves inventory, the damage overlay and the world camera alone.
static constexpr char HudAnchorBytes[] = "48 8D 8D ? ? ? ? 4C 89 EA E8 ? ? ? ?";

static uint8_t* ResolveHudAnchor(int32_t& xDisp)
{
    xDisp = 0;
    auto draw = (uint8_t*)FindGml("gml_Object_SCREEN_Draw_64");
    auto counter = (uintptr_t)FindGml("gml_Script_UpdateUICounter");
    if (!draw || !counter) return nullptr;
    Section body = CreateBody(draw);
    if (!body.start) return nullptr;
    auto end = draw + body.size;
    auto destination = [](const uint8_t* call) { return (uintptr_t)call + 5 + Relative(call + 1); };

    // The large YYC event probes its stack before reserving the frame:
    // mov eax,size / call chkstk / sub rsp,rax / lea rbp,[rsp+bias].
    uint8_t* setup = draw;
    hde64s op;
    while (setup < end && Decode(setup, end, op) && op.opcode >= 0x50 && op.opcode <= 0x57)
        setup += op.len;
    if (end - setup < 21 || setup[0] != 0xB8 || setup[5] != 0xE8 ||
        memcmp(setup + 10, "\x48\x29\xC4\x48\x8D\xAC\x24", 7)) return nullptr;
    int32_t frame = Relative(setup + 1), bias = Relative(setup + 17);
    auto validSlot = [&](int32_t slot)
    {
        return bias >= 0 && slot > 0 && slot % alignof(RValue) == 0 &&
            int64_t(bias) + slot + int64_t(sizeof(RValue)) <= frame;
    };

    uint8_t* stores[3]{};
    int calls = 0, count = 0;
    for (auto p = draw; p < end; p += op.len)
    {
        if (!Decode(p, end, op)) return nullptr;
        if (op.len == 5 && *p == 0xE8 && destination(p) == counter)
        {
            ++calls;
            continue;
        }
        // mov rcx,r13 / lea rdx,[rbp+offset] / add / lea rcx,[rbp+out] /
        // mov rdx,r13 / assign. All three use the same temporary and helpers.
        if (calls != 1 || end - p < 30 || memcmp(p, "\x4C\x89\xE9\x48\x8D\x95", 6) ||
            p[10] != 0xE8 || memcmp(p + 15, "\x48\x8D\x8D", 3) ||
            memcmp(p + 22, "\x4C\x89\xEA\xE8", 4)) continue;
        if (count == 3) return nullptr;
        stores[count++] = p;
    }
    if (calls < 2 || count != 3) return nullptr;
    auto first = stores[0];
    auto add = destination(first + 10), assign = destination(first + 25);
    if (add == assign || !g_text.Contains(add) || !g_text.Contains(assign)) return nullptr;
    int32_t offset = Relative(first + 6), x = Relative(first + 18), y = Relative(stores[2] + 18);
    if (!validSlot(offset) || !validSlot(x) || !validSlot(y) || x != Relative(stores[1] + 18) ||
        std::abs(x - y) < int(sizeof(RValue)) || std::abs(x - offset) < int(sizeof(RValue)) ||
        std::abs(y - offset) < int(sizeof(RValue))) return nullptr;
    for (auto p : stores)
        if (Relative(p + 6) != offset || destination(p + 10) != add || destination(p + 25) != assign)
            return nullptr;

    // Ensure both destinations were constructed as YYC locals and no branch
    // enters any of the instructions a long x64 jump could displace.
    auto site = stores[2] + 15;
    int xLocals = 0, yLocals = 0;
    for (auto p = draw; p < end; p += op.len)
    {
        if (!Decode(p, end, op)) return nullptr;
        if (first - p >= 21 && !memcmp(p, "\xC7\x85", 2) &&
            !memcmp(p + 6, "\xFF\xFF\xFF\x00\x48\xC7\x85", 7) && Relative(p + 17) == 0)
        {
            int32_t local = Relative(p + 13);
            if (Relative(p + 2) != int64_t(local) + int(offsetof(RValue, kind))) continue;
            xLocals += local == x;
            yLocals += local == y;
        }
        if (!(op.flags & F_RELATIVE)) continue;
        if (!(op.flags & (F_IMM8 | F_IMM32))) return nullptr;
        auto target = (uintptr_t)(p + op.len) +
            ((op.flags & F_IMM8) ? int8_t(op.imm.imm8) : int32_t(op.imm.imm32));
        if (target >= (uintptr_t)site && target < (uintptr_t)site + 15) return nullptr;
    }
    if (xLocals != 1 || yLocals != 1) return nullptr;
    xDisp = x;
    return site;
}
