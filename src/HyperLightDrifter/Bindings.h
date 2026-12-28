#pragma once

static int* g_kbmControlSet;
static int (*g_bindingCount)(const void*);
static const RValue* (*g_bindingAt)(const void*, int);

// The player setup event reads the same array for each action. Follow its bounds
// check and element lookup to the runner's two read-only array functions.
static bool ResolveBindings()
{
    g_kbmControlSet = nullptr;
    int* keys = FindVariable("kbmControlSet");
    Section body = CreateBody(FindGml("gml_Object_InputForPlayer1_Other_10"));
    if (!keys || !body.start) return false;

    bool getter = false;
    int matches = 0;
    uintptr_t length = 0, element = 0;
    uint8_t* end = body.start + body.size;
    hde64s op;
    for (uint8_t* p = body.start; p < end; p += op.len)
    {
        if (!Decode(p, end, op)) return false;
        if (end - p >= 22 && !memcmp(p, "\x48\x8B\x0D", 3) && GetterVariable(p) == keys)
        {
            if (getter || memcmp(p + 19, "\x48\x89\xC3", 3)) return false;
            getter = true;
        }
        // call length; mov rcx,[rbx]; cmp eax,index+1; jl error; mov edx,index; call element
        if (!getter || end - p < 27 || op.opcode != 0xE8 || op.len != 5 ||
            memcmp(p + 5, "\x48\x8B\x0B\x83\xF8", 5) || p[11] != 0x0F || p[12] != 0x8C ||
            p[17] != 0xBA || p[22] != 0xE8 || Relative(p + 18) != p[10] - 1) continue;
        uintptr_t count = (uintptr_t)p + 5 + Relative(p + 1);
        uintptr_t at = (uintptr_t)p + 27 + Relative(p + 23);
        if (matches && (length != count || element != at)) return false;
        length = count;
        element = at;
        ++matches;
    }
    // Verify the leaf functions return an int and a borrowed pointer with a 16-byte stride.
    if (matches < 2 || !g_text.Contains(length) || !g_text.Contains(length + 6) ||
        !g_text.Contains(element) || !g_text.Contains(element + 14) ||
        memcmp((void*)length, "\x8B\x81", 2) || *(uint8_t*)(length + 6) != 0xC3 ||
        memcmp((void*)element, "\x48\x63\xC2\x48\xC1\xE0\x04\x48\x03\x81", 10) ||
        *(uint8_t*)(element + 14) != 0xC3) return false;
    g_bindingCount = (decltype(g_bindingCount))length;
    g_bindingAt = (decltype(g_bindingAt))element;
    g_kbmControlSet = keys;
    return true;
}

// Read on the game thread at the time of the shortcut. Rebinding can replace
// the array before the game writes the preferences file.
static bool ReadBindings(bool (&used)[256])
{
    memset(used, 0, sizeof(used));
    const RValue* keys = Global(g_kbmControlSet);
    if (!keys || (keys->kind & 0xFFFFFF) != 2 || !keys->pointer) return false;
    int count = g_bindingCount(keys->pointer);
    if (count < 21 || count > 256) return false;
    for (int i = 0; i < count; ++i)
    {
        const RValue* key = g_bindingAt(keys->pointer, i);
        if (!key) return false;
        unsigned kind = key->kind & 0xFFFFFF;
        if (kind == 1 && i == 6) continue; // Mouse aim
        if (kind != KindReal) return false;
        if (key->real == -999999) continue; // Unassigned
        if (!(key->real >= 0 && key->real < 256) || key->real != (int)key->real) return false;
        used[(int)key->real] = true;
    }
    return true;
}
