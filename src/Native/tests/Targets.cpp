#include "../../MVCI/minhook/include/MinHook.h"
#include "../NativeFix.h"
#include <cassert>
#include <string>

static void Check(const char* pattern, std::initializer_list<BYTE> input, int hits, int last = -1)
{
    BYTE data[32] = {};
    memcpy(data, input.begin(), input.size());
    Target t = { "sample", pattern, false, data };
    CountMatches(t, data, data + input.size());
    assert(!t.error && t.matches == hits && Found(t) == (hits == 1));
    assert(t.at == (last < 0 ? nullptr : data + last));
}

static void Invalid(const char* pattern)
{
    BYTE data[256] = {};
    Target t = { "invalid", pattern, false, data, 1 };
    CountMatches(t, data, data + sizeof(data));
    assert(t.error && !t.at && !t.matches && !Found(t));
}

static void Point(BYTE* operand, BYTE* dest)
{
#ifdef _WIN64
    LONG value = (LONG)(dest - (operand + 4));
#else
    DWORD value = (DWORD)dest;
#endif
    memcpy(operand, &value, 4);
}

void TestStorage(void (*attempt)(BYTE*, BYTE*, bool))
{
    // Each reader has a distinct signature even when both operands are invalid.
    alignas(DWORD) BYTE image[32] = {
        0x8B, 0x05, 0, 0, 0, 0, 0x85, 0xC0,
        0x8B, 0x0D, 0, 0, 0, 0, 0x85, 0xC9
    };
    g_base = image;
    g_imageSize = sizeof(image);
    const DWORD value = 1234;
    BYTE* object = image + 16;
    BYTE* copy = image + 20;
    BYTE* shortRead = image + sizeof(image) - 1;
    memcpy(object, &value, sizeof(value));
    memcpy(copy, &value, sizeof(value));
    for (BYTE* destination : { object, copy, shortRead })
    {
        const bool invalid = destination == shortRead;
        Point(image + 2, invalid ? shortRead : object);
        Point(image + 10, destination);
        Target a = { "reader A", "8B 05 ? ? ? ? 85 C0" };
        Target b = { "reader B", "8B 0D ? ? ? ? 85 C9" };
        CountMatches(a, image, image + 16);
        CountMatches(b, image, image + 16);
        assert(Found(a) && Found(b) && a.at == image && b.at == image + 8);
        BYTE* left = AddressIn(a, 2, sizeof(value));
        BYTE* right = AddressIn(b, 2, sizeof(value));
        if (invalid)
        {
            assert(!left && !right);
        }
        else
        {
            assert(left == object && right == destination);
            assert(!memcmp(left, &value, sizeof(value)) && !memcmp(right, &value, sizeof(value)));
        }
        attempt(left, right, destination == object);
    }
}

void TestCalls(void (*attempt)(bool, bool))
{
    // Move both routines and reverse their order to test both signs of rel32.
    for (bool moved : { false, true })
    {
        BYTE image[64] = {};
        g_base = image;
        g_imageSize = sizeof(image);
        BYTE* from = image + (moved ? 48 : 8);
        BYTE* to = image + (moved ? 32 : 24);
        BYTE* other = image + 16;
        const BYTE code[] = { 0x85, 0xC0, 0xE8, 0, 0, 0, 0, 0xC3 };
        const BYTE routine[] = { 0x33, 0xC0, 0xC3 };
        memcpy(from, code, sizeof(code));
        memcpy(to, routine, sizeof(routine));
        *other = 0xC3;

        for (BYTE* destination : { to, other })
        {
            LONG delta = LONG(destination - (from + 7));
            memcpy(from + 3, &delta, sizeof(delta));
            Target caller = { "caller", "85 C0 E8 ? ? ? ? C3" };
            Target callee = { "callee", "33 C0 C3" };
            CountMatches(caller, image, image + sizeof(image));
            CountMatches(callee, image, image + sizeof(image));
            assert(Found(caller) && caller.at == from && Found(callee) && callee.at == to);
            attempt(CallsTarget(caller, 3, callee), destination == to);
            if (destination != to) continue;

            for (int count : { 0, 2 })
            {
                Target ambiguous = caller;
                ambiguous.matches = count;
                assert(!CallsTarget(ambiguous, 3, callee));
                ambiguous = callee;
                ambiguous.matches = count;
                assert(!CallsTarget(caller, 3, ambiguous));
            }
            assert(!CallsTarget(caller, 0, callee) && !CallsTarget(caller, INT_MAX, callee));
            Target shortPattern = caller;
            shortPattern.bytes = "85 C0 E8 ? ? ?";
            assert(!CallsTarget(shortPattern, 3, callee));
            from[2] = 0xE9;
            assert(!CallsTarget(caller, 3, callee));
            from[2] = 0xE8;
            g_imageSize = DWORD((moved ? from + 6 : to + 1) - image);
            assert(!CallsTarget(caller, 3, callee));
            g_imageSize = sizeof(image);
        }
    }
}

void TestTargets()
{
    Check("? A1", { 0, 161 }, 1, 0);
    Check("? A1", { 19, 161 }, 1, 0);
    Check("? A1", { 0, 161, 19, 161 }, 2, 2);
    Check(" ? ?? a1\t? 04 ", { 0, 15, 1, 161, 8, 4 }, 1, 1);
    Check("01 ? 03", { 1, 2, 4, 1, 0, 3 }, 1, 3);
    Check("01 ? 03", { 1, 2, 4 }, 0);
    Check("01 ? 03", { 1, 2 }, 0);
    Check("01 ? 01", { 1, 1, 1, 1, 1 }, 3, 2);
    Check("00", { 0, 1, 0 }, 2, 2);
    for (auto p : { "", " \t", "?", "?? ?", "0", "0G", "FF?", "0x01", "000", "??A", "?2", "11 ???", "-1" })
        Invalid(p);
    Invalid(nullptr);
    std::string full;
    for (int i = 0; i < 128; ++i) full += "00 ";
    BYTE zeros[128] = {};
    Target exact = { "limit", full.c_str() };
    CountMatches(exact, zeros, zeros + sizeof(zeros));
    assert(Found(exact));
    Invalid((full + "11").c_str());

    alignas(16) BYTE image[2048] = {};
    g_base = image;
    ((IMAGE_DOS_HEADER*)image)->e_lfanew = 128;
    auto nt = (IMAGE_NT_HEADERS*)(image + 128);
    nt->OptionalHeader.SizeOfImage = sizeof(image);
    nt->FileHeader.SizeOfOptionalHeader = sizeof(nt->OptionalHeader);
    nt->FileHeader.NumberOfSections = 3;
    auto section = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < 3; ++i)
    {
        section[i].VirtualAddress = 1024 + i * 128;
        section[i].Misc.VirtualSize = 128;
        section[i].Characteristics = i ? IMAGE_SCN_CNT_INITIALIZED_DATA : IMAGE_SCN_MEM_EXECUTE;
        image[section[i].VirtualAddress] = 17;
    }
    section[2].Characteristics |= IMAGE_SCN_MEM_DISCARDABLE;
    BYTE* code = image + 1024;
    BYTE* data = code + 128;
    Target a = { "code", "11" }, b = { "data", "11", true };
    Target* list[] = { &a, &b };
    FindTargets(list, 2);
    assert(Found(a) && a.at == code && Found(b) && b.at == data);
    code[127] = 17;
    data[0] = 0;
    FindTargets(list, 2);
    assert(!a.at && a.matches == 2 && !b.at && !b.matches);
    section[2].Characteristics = IMAGE_SCN_MEM_EXECUTE;
    FindTargets(list, 2);
    assert(!a.at && a.matches == 3);
    section[2].VirtualAddress = sizeof(image) - 1;
    FindTargets(list, 2);
    assert(a.error && !a.at);
    section[2].VirtualAddress = 1280;

    const wchar_t text[] = L"sample";
    section[0].Misc.VirtualSize = section[2].Misc.VirtualSize = 5;
    memcpy(image + 800, text, sizeof(text));
    Target ref = { "reference", "11 ? ? ? ?", false, nullptr, 0, text, 1 };
    Target* refs[] = { &ref };
    Point(code + 1, image + 800);
    Point(code + 257, data);
    FindTargets(refs, 1);
    assert(Found(ref) && ref.at == code && ref.rejectedReferences == 1);
    assert(AddressIn(ref, 1, sizeof(text)) == image + 800);
    assert(!AddressIn(ref, -1) && !AddressIn(ref, 2) && !AddressIn(ref, INT_MAX));
    assert(!AddressIn(ref, 1, SIZE_MAX) && !AddressIn(ref, 1, 0));
    Point(code + 1, image + sizeof(image) - 1);
    assert(AddressIn(ref, 1) && !AddressIn(ref, 1, 2));
    FindTargets(refs, 1);
    assert(!ref.at && ref.rejectedReferences == 2);
    Point(code + 1, image + 800);
    Point(code + 257, image + 800);
    FindTargets(refs, 1);
    assert(ref.matches == 2 && !ref.at);
    ref.displacement = INT_MAX;
    FindTargets(refs, 1);
    assert(ref.error && !ref.at);
    ref.displacement = -1;
    FindTargets(refs, 1);
    assert(ref.error && !ref.at);
    ref.displacement = 1;
    ref.at = image + sizeof(image) - 2;
    ref.matches = 1;
    ref.error = nullptr;
    assert(!AddressIn(ref, 1));
}
