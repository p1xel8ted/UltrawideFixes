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

static int* GetterVariable(const uint8_t* getter)
{
    if (memcmp(getter + 7, "\x8B\x15", 2) || memcmp(getter + 13, "\x48\x8B\x01\xFF\x50\x08", 6))
        return nullptr;
    uintptr_t globals = (uintptr_t)getter + 7 + Relative(getter + 3);
    uintptr_t variable = (uintptr_t)getter + 13 + Relative(getter + 9);
    if (globals != (uintptr_t)g_globals || variable % 8 ||
        !g_data.Contains(variable - 8) || !g_data.Contains(variable + 7)) return nullptr;
    return (int*)variable;
}

// The compiler caches each global's RValue pointer in the stack frame. Accept just one
// definition of this slot, from globals->vtable[1](globals, variableId).
static int* SlotVariable(uint8_t* begin, uint8_t* load)
{
    int32_t slot = Relative(load + 3);
    if (slot % 8) return nullptr;
    int* id = nullptr;
    uint8_t* getterStart = nullptr;
    int* heldInRbx = nullptr;
    hde64s op;
    for (uint8_t* p = begin; p < load; p += op.len)
    {
        if (!Decode(p, load, op)) return nullptr;
        // The startup bindings are unconditional. A branch could skip the getter.
        if (!id && (((op.flags & F_RELATIVE) && op.opcode != 0xE8) ||
            (op.opcode == 0xFF && (op.modrm_reg == 4 || op.modrm_reg == 5)) ||
            op.opcode == 0xC2 || op.opcode == 0xC3)) return nullptr;
        if (op.len == 7 && !memcmp(p, "\x48\x8B\x0D", 3)) getterStart = p;
        // roomHei is kept in nonvolatile RBX while the compiler looks up other
        // globals. Only follow it through the observed loads, stores and calls.
        if (getterStart && p - getterStart == 19 && op.len == 3 && !memcmp(p, "\x48\x89\xC3", 3))
            heldInRbx = GetterVariable(getterStart);
        else if (heldInRbx && !(op.opcode == 0x8B && op.modrm_reg != 3) &&
                 !((op.opcode == 0x89 || op.opcode == 0xC7) && (op.modrm_mod != 3 || op.modrm_rm != 3)) &&
                 !(op.len == 3 && !memcmp(p, "\xFF\x50\x08", 3)))
            heldInRbx = nullptr;
        // A second save or partial overwrite would invalidate the cached pointer.
        bool frame = op.modrm_rm == 5 || ((op.flags & F_SIB) && op.sib_base == 5);
        if ((op.modrm_mod == 1 || op.modrm_mod == 2) && frame && !op.rex_b && op.opcode != 0x8B)
        {
            if ((op.flags & F_SIB) && (op.sib_index != 4 || op.rex_x)) return nullptr;
            int64_t offset = op.modrm_mod == 1 ? (int8_t)op.disp.disp8 : (int32_t)op.disp.disp32;
            int size = op.opcode == 0x0F ? 16 : 8;
            if (offset + size <= slot || offset >= (int64_t)slot + 8) continue;
            if (id || offset != slot || op.len != 7) return nullptr;
            if (getterStart && p - getterStart == 19 && !memcmp(p, "\x48\x89\x85", 3))
                id = GetterVariable(getterStart);
            else if (!memcmp(p, "\x48\x89\x9D", 3))
                id = heldInRbx;
            if (!id) return nullptr;
        }
    }
    return id;
}

struct DimensionTarget
{
    uint8_t* immediate;
    const char* error;
};

static DimensionTarget SelectDimension(void* create, bool height)
{
    Section body = CreateBody(create);
    if (!body.start) return { nullptr, "missing or ambiguous SCREEN Create function range" };
    int* view = height ? g_vh : g_vw;
    if (!view || !g_data.Contains((uintptr_t)g_globals) || !g_data.Contains((uintptr_t)g_globals + 7))
        return { nullptr, "missing or ambiguous view record or invalid globals" };

    // Both dimensions have a second store for the room itself. Never patch that one.
    const uint64_t literal = height ? 0x4070E00000000000ULL : 0x407E000000000000ULL;
    uint8_t* target = nullptr;
    uint8_t* end = body.start + body.size;
    uint8_t* load = nullptr;
    hde64s op;
    for (uint8_t* p = body.start; p < end; p += op.len)
    {
        if (!Decode(p, end, op)) return { nullptr, "invalid instruction in SCREEN Create" };
        if (op.len == 7 && !memcmp(p, "\x48\x8B\x85", 3)) load = p;
        if (!(op.flags & F_IMM64) || op.imm.imm64 != literal) continue;

        // mov rax,[rbp+slot]; mov dword ptr [rax+12],KindReal; mov rcx,value; mov [rax],rcx
        if (!load || p - load != 14 || end - p < 13 ||
            memcmp(load + 7, "\xC7\x40\x0C\0\0\0\0\x48\xB9", 9) || memcmp(p + 10, "\x48\x89\x08", 3))
            return { nullptr, "unexpected dimension assignment in SCREEN Create" };

        int* id = SlotVariable(body.start, load);
        if (!id) return { nullptr, "unverified global binding for a dimension store" };
        if (id != view)
        {
            if (id == FindVariable(height ? "roomHei" : "roomWid", true)) continue;
            return { nullptr, "unknown destination for a dimension store" };
        }
        if (target) return { nullptr, "multiple view assignments for this dimension" };
        target = p + 2;
    }
    return { target, target ? nullptr : "no verified view assignment for this dimension" };
}
