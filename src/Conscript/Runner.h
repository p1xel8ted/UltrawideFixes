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

    bool Contains(ULONG_PTR address, size_t length = 1) const
    {
        return length <= size && address - (ULONG_PTR)start <= size - length;
    }
};

static Section g_text, g_rdata, g_data;

static bool ReadSections()
{
    auto nt = (IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64) return false;
    g_imageSize = nt->OptionalHeader.SizeOfImage;
    g_text = g_rdata = g_data = {};
    auto section = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, section++)
    {
        Section* dest;
        if (!strncmp((char*)section->Name, ".text", 8)) dest = &g_text;
        else if (!strncmp((char*)section->Name, ".rdata", 8)) dest = &g_rdata;
        else if (!strncmp((char*)section->Name, ".data", 8)) dest = &g_data;
        else continue;
        bool executable = (section->Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
        if (dest->start || executable != (dest == &g_text) ||
            (dest == &g_data && !(section->Characteristics & IMAGE_SCN_MEM_WRITE)) ||
            !ReadableImageRange(section->VirtualAddress, section->Misc.VirtualSize)) return false;
        *dest = { g_base + section->VirtualAddress, section->Misc.VirtualSize };
    }
    return g_text.size >= 25 && g_rdata.start && g_data.start && (ULONG_PTR)g_data.start % 8 == 0;
}

static ULONG_PTR Relative(const BYTE* operand)
{
    LONG value;
    memcpy(&value, operand, sizeof(value));
    return (ULONG_PTR)operand + sizeof(value) + value;
}

static void ReportTarget(Target& target)
{
    Target* list[] = { &target };
    LogTargets(list, 1);
}

// The game keeps {name, value} pairs in its data. Only a single match counts.
template <typename Test>
static ULONG_PTR* FindPair(const char* name, Test test, int& matches)
{
    size_t length = strlen(name) + 1;
    ULONG_PTR* match = nullptr;
    for (size_t off = 0; off + 16 <= g_data.size; off += 8)
    {
        auto p = (ULONG_PTR*)(g_data.start + off);
        if (!g_rdata.Contains(*p, length) || memcmp((const void*)*p, name, length) || !test(p[1])) continue;
        match = p;
        matches++;
    }
    return matches == 1 ? match : nullptr;
}

// The compiled code of a script or event, such as "gml_Object_Game_Create_0".
static Target Gml(const char* name)
{
    Target target{ name };
    auto pair = FindPair(name, [](ULONG_PTR value) { return g_text.Contains(value); }, target.matches);
    if (pair) target.at = (BYTE*)pair[1];
    ReportTarget(target);
    return target;
}

// Where the game keeps the number of a variable. The numbers are filled in as the game starts.
static int* FindVariable(const char* name)
{
    Target target{ name, nullptr, true };
    auto pair = FindPair(name, [](ULONG_PTR value) { return (value >> 32) == 0; }, target.matches);
    if (pair) target.at = (BYTE*)&pair[1];
    ReportTarget(target);
    return (int*)target.at;
}

// The compiled page events pass sprite arguments directly to the native
// renderer. Identify a draw by its stack arguments and verify the call.
static BYTE* SpriteCall(Target site, BYTE* begin, BYTE* end, const Target& renderer)
{
    CountMatches(site, begin, end);
    ReportTarget(site);
    NativePattern pattern;
    if (!Found(site) || ParsePattern(site, pattern) || !CallsTarget(site, pattern.length - 4, renderer)) return nullptr;
    return site.at + pattern.length;
}

// Verify a known draw in the named event. Include layers on either side of
// it: the storage box draws its belt before its shadow, the inventory after.
static Section PageRange(Target site, BYTE* begin, BYTE* end, const Target& renderer)
{
    if (!SpriteCall(site, begin, end, renderer)) return {};
    return { begin, (size_t)(end - begin) };
}

static Section PageDraw(const Target& event, Target site, const Target& renderer)
{
    if (!Found(event) || !Found(renderer)) return {};
    DWORD64 base = 0;
    auto fn = RtlLookupFunctionEntry((DWORD64)event.at, &base, nullptr);
    if (!fn || base != (DWORD64)g_base || g_base + fn->BeginAddress != event.at ||
        fn->EndAddress <= fn->BeginAddress || !g_text.Contains((ULONG_PTR)event.at, fn->EndAddress - fn->BeginAddress))
        return {};
    return PageRange(site, event.at, g_base + fn->EndAddress, renderer);
}

struct Builtin
{
    const char* name;
    BYTE* at;
    int matches;
    ULONG_PTR registrar;

    BuiltinFn Fn() const { return matches == 1 ? (BuiltinFn)at : nullptr; }
    Target AsTarget() const { return { name, nullptr, false, matches == 1 ? at : nullptr, matches }; }
};

// The registration calls and global variable reads each share one destination across thousands
// of sites. Reject a split vote or a small sample instead of relying on the first occurrence.
struct References
{
    struct Entry { ULONG_PTR address; int count; };
    Entry seen[32] = {};
    int kinds = 0, total = 0;

    void Add(ULONG_PTR address)
    {
        if (kinds > _countof(seen)) return;
        int i = 0;
        while (i < kinds && seen[i].address != address) i++;
        if (i == kinds) kinds++;
        if (i == _countof(seen)) return;
        seen[i].address = address;
        seen[i].count++;
        total++;
    }

    ULONG_PTR Common(const char* name) const
    {
        if (kinds <= _countof(seen))
        {
            for (int i = 0; i < kinds; i++)
            {
                if (seen[i].count < 100 || seen[i].count * 10 < total * 9) continue;
                Log("%s found at +0x%llX, used by %d of %d matching places.", name,
                    (unsigned long long)(seen[i].address - (ULONG_PTR)g_base), seen[i].count, total);
                return seen[i].address;
            }
        }
        Log("%s not found: %d matching places, %d addresses, no clear result.", name, total, kinds);
        return 0;
    }
};

// The compiler loads the function into RDX, the name into RCX and the argument count into R8D.
// Match the whole registration through its call. An unrelated LEA nearby is not enough.
static void FindBuiltins(Builtin* const* wanted, int count)
{
    References calls;
    for (int i = 0; i < count; i++) *wanted[i] = { wanted[i]->name };
    BYTE* end = g_text.start + g_text.size;
    for (BYTE* p = g_text.start; end - p >= 22; p++)
    {
        p = (BYTE*)memchr(p, 0x48, end - p - 21);
        if (!p) break;
        if (p[1] != 0x8D || p[2] != 0x15) continue;
        BYTE* name = p + 7;
        if (!memcmp(name, "\x45\x33\xC0", 3)) name += 3; // xor r8d, r8d
        else if (!memcmp(name, "\x41\xB8", 2)) name += 6; // mov r8d, count
        else if (memcmp(p + 14, "\x45\x8D\x41", 3)) continue; // lea r8d, [r9 + count]
        BYTE* call = name == p + 7 ? p + 18 : name + 7;
        if (end - call < 5 || memcmp(name, "\x48\x8D\x0D", 3) || *call != 0xE8) continue;
        ULONG_PTR function = Relative(p + 3), text = Relative(name + 3), registrar = Relative(call + 1);
        if (!g_text.Contains(function) || !g_rdata.Contains(text) || !g_text.Contains(registrar)) continue;
        calls.Add(registrar);
        for (int i = 0; i < count; i++)
        {
            Builtin& target = *wanted[i];
            size_t length = strlen(target.name) + 1;
            if (!g_rdata.Contains(text, length) || memcmp((const void*)text, target.name, length)) continue;
            target.at = (BYTE*)function;
            target.registrar = registrar;
            target.matches++;
        }
    }
    ULONG_PTR expected = calls.Common("GameMaker function registration");
    for (int i = 0; i < count; i++)
    {
        Builtin& entry = *wanted[i];
        Target target = entry.AsTarget();
        if (entry.matches == 1 && entry.registrar != expected)
        {
            entry.at = nullptr;
            target.error = "unexpected registration call destination";
        }
        ReportTarget(target);
    }
}

// The object holding the global variables. Compiled code reaches it the same way everywhere:
// mov rcx, [globals]; mov rax, [rcx]; mov edx, [id]; call [rax+8].
static void** g_globals;

static bool FindGlobals()
{
    References reads;
    BYTE* end = g_text.start + g_text.size - 18;
    for (BYTE* p = g_text.start; p < end; p++)
    {
        p = (BYTE*)memchr(p, 0x48, end - p);
        if (!p) break;
        if (p[1] != 0x8B || p[2] != 0x0D || p[7] != 0x48 || p[8] != 0x8B || p[9] != 0x01 || p[10] != 0x8B || p[11] != 0x15 ||
            p[16] != 0xFF || p[17] != 0x50 || p[18] != 0x08) continue;
        ULONG_PTR address = Relative(p + 3), id = Relative(p + 12);
        if (address % 8 || !g_data.Contains(address, sizeof(void*)) || id % 4 || !g_data.Contains(id, sizeof(int))) continue;
        reads.Add(address);
    }
    g_globals = (void**)reads.Common("Global variables");
    return g_globals != nullptr;
}

static RValue* Field(void* owner, int* id)
{
    // Variable indices start at -1. Only call the accessor on a live object passed by the
    // runner, once its index is assigned and the second virtual function belongs to the game.
    if (!owner || (ULONG_PTR)owner % alignof(void*) || !id || *id < 0) return nullptr;
    typedef RValue* (*GetFn)(void* self, int id);
    auto table = *(GetFn**)owner;
    if ((ULONG_PTR)table % alignof(GetFn) || !g_rdata.Contains((ULONG_PTR)table, 2 * sizeof(GetFn)) ||
        !g_text.Contains((ULONG_PTR)table[1])) return nullptr;
    RValue* value = table[1](owner, *id);
    return (ULONG_PTR)value % alignof(RValue) == 0 ? value : nullptr;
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
    if (!value || !std::isfinite(Number(value)) || !std::isfinite(number)) return false;
    value->real = number;
    value->kind = 0;
    return true;
}

static bool SetGlobal(int* id, double number) { return SetField(g_globals ? *g_globals : nullptr, id, number); }
