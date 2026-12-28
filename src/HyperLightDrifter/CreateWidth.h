#pragma once
#include "minhook/src/hde/hde64.h"

// SCREEN Create is one x64 function. Ignore adjacent events even if they share the same literals.
static Section CreateBody(void* create)
{
    if (!g_functions.start || g_functions.size % sizeof(RUNTIME_FUNCTION)) return {};
    auto entries = (const RUNTIME_FUNCTION*)g_functions.start;
    size_t count = g_functions.size / sizeof(*entries);
    const RUNTIME_FUNCTION* match = nullptr;
    for (size_t i = 0; i < count; ++i)
    {
        const auto& entry = entries[i];
        if ((uintptr_t)g_base + entry.BeginAddress != (uintptr_t)create) continue;
        if (match || entry.EndAddress <= entry.BeginAddress ||
            !g_text.Contains((uintptr_t)g_base + entry.EndAddress - 1)) return {};
        match = &entry;
    }
    if (!match) return {};
    for (size_t i = 0; i < count; ++i)
    {
        const auto& entry = entries[i];
        if (&entry != match && entry.BeginAddress < match->EndAddress && entry.EndAddress > match->BeginAddress) return {};
    }
    return { (uint8_t*)create, match->EndAddress - match->BeginAddress };
}

// Only decode complete instructions. HDE may inspect up to 15 bytes.
static bool Decode(const uint8_t* p, const uint8_t* end, hde64s& op)
{
    uint8_t tail[15] = {};
    if (end - p < 15)
    {
        memcpy(tail, p, end - p);
        hde64_disasm(tail, &op);
    }
    else
    {
        hde64_disasm(p, &op);
    }
    return op.len && !(op.flags & F_ERROR) && op.len <= end - p;
}

// The compiler caches each global's RValue pointer in the stack frame. Accept just one
// definition of this slot, from globals->vtable[1](globals, variableId).
static int* SlotVariable(uint8_t* begin, uint8_t* load)
{
    int32_t slot = Relative(load + 3);
    if (slot % 8) return nullptr;
    int* id = nullptr;
    uint8_t* getterStart = nullptr;
    hde64s op;
    for (uint8_t* p = begin; p < load; p += op.len)
    {
        if (!Decode(p, load, op)) return nullptr;
        // The startup bindings are unconditional. A branch could skip the getter.
        if (!id && (((op.flags & F_RELATIVE) && op.opcode != 0xE8) ||
            (op.opcode == 0xFF && (op.modrm_reg == 4 || op.modrm_reg == 5)) ||
            op.opcode == 0xC2 || op.opcode == 0xC3)) return nullptr;
        if (op.len == 7 && !memcmp(p, "\x48\x8B\x0D", 3)) getterStart = p;
        // A second save or partial overwrite would invalidate the cached pointer.
        bool frame = op.modrm_rm == 5 || ((op.flags & F_SIB) && op.sib_base == 5);
        if ((op.modrm_mod == 1 || op.modrm_mod == 2) && frame && !op.rex_b && op.opcode != 0x8B)
        {
            if ((op.flags & F_SIB) && (op.sib_index != 4 || op.rex_x)) return nullptr;
            int64_t offset = op.modrm_mod == 1 ? (int8_t)op.disp.disp8 : (int32_t)op.disp.disp32;
            int size = op.opcode == 0x0F ? 16 : 8;
            if (offset + size <= slot || offset >= (int64_t)slot + 8) continue;
            if (offset != slot) return nullptr;
            // mov rcx,[rip+globals]; mov edx,[rip+id]; mov rax,[rcx]; call [rax+8]; mov [rbp+slot],rax
            const uint8_t getter[] = { 0x48,0x8B,0x01, 0xFF,0x50,0x08, 0x48,0x89,0x85 };
            if (id || !getterStart || p - getterStart != 19 || op.len != 7 ||
                memcmp(getterStart + 7, "\x8B\x15", 2) ||
                memcmp(p - 6, getter, sizeof(getter))) return nullptr;
            uintptr_t globals = (uintptr_t)getterStart + 7 + Relative(getterStart + 3);
            uintptr_t variable = (uintptr_t)p - 6 + Relative(getterStart + 9);
            if (globals != (uintptr_t)g_globals || variable % 8 ||
                !g_data.Contains(variable - 8) || !g_data.Contains(variable + 7)) return nullptr;
            id = (int*)variable;
        }
    }
    return id;
}

struct WidthTarget
{
    uint8_t* immediate;
    const char* error;
};

static WidthTarget SelectWidth(void* create)
{
    Section body = CreateBody(create);
    if (!body.start) return { nullptr, "missing or ambiguous SCREEN Create function range" };
    if (!g_vw || !g_data.Contains((uintptr_t)g_globals) || !g_data.Contains((uintptr_t)g_globals + 7))
        return { nullptr, "missing or ambiguous vw record or invalid globals" };

    // Start at decoded 480.0 literals. Even a second, unfamiliar store must veto a known one.
    uint8_t* target = nullptr;
    uint8_t* end = body.start + body.size;
    uint8_t* load = nullptr;
    hde64s op;
    for (uint8_t* p = body.start; p < end; p += op.len)
    {
        if (!Decode(p, end, op)) return { nullptr, "invalid instruction in SCREEN Create" };
        if (op.len == 7 && !memcmp(p, "\x48\x8B\x85", 3)) load = p;
        if (!(op.flags & F_IMM64) || op.imm.imm64 != 0x407E000000000000ULL) continue;

        // mov rax,[rbp+slot]; mov dword ptr [rax+12],KindReal; mov rcx,480.0; mov [rax],rcx
        if (!load || p - load != 14 || end - p < 13 ||
            memcmp(load + 7, "\xC7\x40\x0C\0\0\0\0\x48\xB9", 9) || memcmp(p + 10, "\x48\x89\x08", 3))
            return { nullptr, "unexpected 480 assignment in SCREEN Create" };

        int* id = SlotVariable(body.start, load);
        if (!id) return { nullptr, "unverified global binding for a 480 store" };
        if (id != g_vw)
        {
            if (id == FindVariable("roomWid", true)) continue;
            return { nullptr, "unknown destination for a 480 store" };
        }
        if (target) return { nullptr, "multiple vw assignments in SCREEN Create" };
        target = p + 2;
    }
    return { target, target ? nullptr : "no verified vw assignment in SCREEN Create" };
}
