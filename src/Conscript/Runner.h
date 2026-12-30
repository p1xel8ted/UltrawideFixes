#pragma once
// The game is GameMaker compiled to native code. Scripts, events, GameMaker's own functions and
// variables are all found by name at start-up, so an update that only moves code does not matter.

struct RValue
{
    union
    {
        double real;
        void* pointer;
    };
    unsigned int flags;
    unsigned int kind;
};

typedef void (*BuiltinFn)(RValue* result, void* self, void* other, int argc, RValue* args);
typedef void (*EventFn)(void* self, void* other);
typedef RValue* (*ScriptFn)(void* self, void* other, RValue* result, int argc, RValue** args);

struct Section
{
    BYTE* start;
    size_t size;

    bool Contains(ULONG_PTR address) const { return address >= (ULONG_PTR)start && address < (ULONG_PTR)start + size; }
};

static Section g_text, g_rdata, g_data;

static bool ReadSections()
{
    auto nt = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
    auto section = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, section++)
    {
        Section s = { g_base + section->VirtualAddress, section->Misc.VirtualSize };
        if (!strncmp((char*)section->Name, ".text", 8)) g_text = s;
        if (!strncmp((char*)section->Name, ".rdata", 8)) g_rdata = s;
        if (!strncmp((char*)section->Name, ".data", 8)) g_data = s;
    }
    return g_text.start && g_rdata.start && g_data.start;
}

static LONG Relative(const BYTE* p) { LONG value; memcpy(&value, p, 4); return value; }

static int FindStrings(const char* text, ULONG_PTR* found, int max)
{
    size_t length = strlen(text) + 1;
    int count = 0;
    BYTE* end = g_rdata.start + g_rdata.size - length;
    for (BYTE* p = g_rdata.start + 1; p < end && count < max; p++)
    {
        p = (BYTE*)memchr(p, text[0], end - p);
        if (!p) break;
        if (p[-1] == 0 && !memcmp(p, text, length)) found[count++] = (ULONG_PTR)p;
    }
    return count;
}

// The game keeps {name, value} pairs in its data. Only a single match counts.
template <typename Test>
static ULONG_PTR* FindPair(const char* name, Test test)
{
    ULONG_PTR strings[8];
    int count = FindStrings(name, strings, 8);
    ULONG_PTR* match = nullptr;
    for (size_t off = 0; count && off + 16 <= g_data.size; off += 8)
    {
        auto p = (ULONG_PTR*)(g_data.start + off);
        for (int i = 0; i < count; i++)
        {
            if (*p != strings[i] || !test(p[1])) continue;
            if (match) return nullptr;
            match = p;
        }
    }
    return match;
}

// The compiled code of a script or event, such as "gml_Object_Game_Create_0".
static Target Gml(const char* name)
{
    auto pair = FindPair(name, [](ULONG_PTR value) { return g_text.Contains(value); });
    return { name, nullptr, false, pair ? (BYTE*)pair[1] : nullptr, pair ? 1 : 0 };
}

// Where the game keeps the number of a variable. The numbers are filled in as the game starts.
static int* FindVariable(const char* name)
{
    auto pair = FindPair(name, [](ULONG_PTR value) { return (value >> 32) == 0; });
    if (!pair) Log("Variable \"%s\" not found.", name);
    return pair ? (int*)&pair[1] : nullptr;
}

struct Builtin
{
    const char* name;
    BYTE* at;
    int matches;

    BuiltinFn Fn() const { return matches == 1 ? (BuiltinFn)at : nullptr; }
    Target AsTarget() const { return { name, nullptr, false, matches == 1 ? at : nullptr, matches }; }
};

// GameMaker hands its functions over by name: lea rdx, <function>; ... lea rcx, "<name>"; call.
static void FindBuiltins(Builtin* const* wanted, int count)
{
    ULONG_PTR strings[24][4];
    int found[24];
    for (int i = 0; i < count; i++) found[i] = FindStrings(wanted[i]->name, strings[i], 4);
    BYTE* end = g_text.start + g_text.size - 16;
    for (BYTE* p = g_text.start + 24; p < end; p++)
    {
        p = (BYTE*)memchr(p, 0x48, end - p);
        if (!p) break;
        if (p[1] != 0x8D || p[2] != 0x0D) continue;
        ULONG_PTR text = (ULONG_PTR)p + 7 + Relative(p + 3);
        if (!g_rdata.Contains(text)) continue;
        for (int i = 0; i < count; i++)
        {
            for (int k = 0; k < found[i]; k++)
            {
                if (text != strings[i][k]) continue;
                for (BYTE* q = p - 7; q > p - 24; q--)
                {
                    if (q[0] != 0x48 || q[1] != 0x8D || q[2] != 0x15) continue;
                    ULONG_PTR function = (ULONG_PTR)q + 7 + Relative(q + 3);
                    if (g_text.Contains(function))
                    {
                        wanted[i]->at = (BYTE*)function;
                        wanted[i]->matches++;
                    }
                    break;
                }
            }
        }
    }
}

// The object holding the global variables. Compiled code reaches it the same way everywhere:
// mov rcx, [globals]; mov rax, [rcx]; mov edx, [id]; call [rax+8].
// A few single objects are read the same way, so nearly all of the matches have to agree.
static void** g_globals;

static bool FindGlobals()
{
    struct { ULONG_PTR address; int count; } seen[32] = {};
    int kinds = 0, total = 0;
    BYTE* end = g_text.start + g_text.size - 20;
    for (BYTE* p = g_text.start; p < end; p++)
    {
        p = (BYTE*)memchr(p, 0x48, end - p);
        if (!p) break;
        if (p[1] != 0x8B || p[2] != 0x0D || p[7] != 0x48 || p[8] != 0x8B || p[9] != 0x01 || p[10] != 0x8B || p[11] != 0x15 ||
            p[16] != 0xFF || p[17] != 0x50 || p[18] != 0x08) continue;
        ULONG_PTR address = (ULONG_PTR)p + 7 + Relative(p + 3);
        if (address % 8 || !g_data.Contains(address) || !g_data.Contains(address + 7)) continue;
        int i = 0;
        while (i < kinds && seen[i].address != address) i++;
        if (i == _countof(seen)) return false;
        if (i == kinds) seen[kinds++].address = address;
        seen[i].count++;
        total++;
    }
    for (int i = 0; i < kinds; i++)
    {
        if (seen[i].count < 100 || seen[i].count * 10 < total * 9) continue;
        g_globals = (void**)seen[i].address;
        Log("Global variables found at +0x%llX, used by %d of %d matching places.",
            (unsigned long long)(seen[i].address - (ULONG_PTR)g_base), seen[i].count, total);
        return true;
    }
    Log("Global variables not found: %d matching places, %d addresses, none used by nearly all of them.", total, kinds);
    return false;
}

static RValue* Field(void* owner, int* id)
{
    if (!owner || !id) return nullptr;
    typedef RValue* (*GetFn)(void* self, int id);
    return (*(GetFn**)owner)[1](owner, *id);
}

static RValue* Global(int* id) { return Field(g_globals ? *g_globals : nullptr, id); }

static double Number(const RValue* value)
{
    if (!value) return NAN;
    switch (value->kind & 0xFFFFFF)
    {
    case 0: case 13: return value->real;
    case 7: return (double)*(const int*)value;
    case 10: return (double)*(const long long*)value;
    }
    return NAN;
}

static double GlobalNumber(int* id) { return Number(Global(id)); }

static bool SetField(void* owner, int* id, double number)
{
    RValue* value = Field(owner, id);
    if (!value || std::isnan(Number(value))) return false;
    value->real = number;
    value->kind = 0;
    return true;
}

static bool SetGlobal(int* id, double number) { return SetField(g_globals ? *g_globals : nullptr, id, number); }
