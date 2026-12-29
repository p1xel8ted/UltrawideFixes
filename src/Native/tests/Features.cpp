#include "../../MVCI/minhook/include/MinHook.h"
#include <cassert>
#include <fstream>
#include <string>

static void* failEnable;
static void* failRemove;
static int creates;
static MH_STATUS Create(void* at, void* hook, void** original)
{
    ++creates;
    return MH_CreateHook(at, hook, original);
}

static MH_STATUS Enable(void* at)
{
    return at == failEnable ? MH_ERROR_MEMORY_PROTECT : MH_EnableHook(at);
}

static MH_STATUS Remove(void* at)
{
    return at == failRemove ? MH_ERROR_MEMORY_PROTECT : MH_RemoveHook(at);
}

#define MH_CreateHook Create
#define MH_EnableHook Enable
#define MH_RemoveHook Remove
#include "../NativeFix.h"
#undef MH_CreateHook
#undef MH_EnableHook
#undef MH_RemoveHook

void TestTargets();
void TestStorage(void (*attempt)(BYTE*, BYTE*, bool));
void TestCalls(void (*attempt)(bool, bool));
using Fn = int (*)();
static Fn first, second, timing;
__declspec(noinline) static int One() { return 1; }
__declspec(noinline) static int Two() { return 2; }
__declspec(noinline) static int Clock() { return 3; }
static int ReplaceOne() { return first() + 10; }
static int ReplaceTwo() { return second() + 10; }
static int ReplaceClock() { return timing() + 10; }

static std::string events;
static bool Apply(void* context)
{
    events += *(char*)context;
    return true;
}
static bool Undo(void* context)
{
    events += *(char*)context;
    return true;
}

static void AttemptStorage(BYTE* left, BYTE* right, bool expected)
{
    const int before = creates;
    char write = 'w';
    Target action = { "action", "01", false, (BYTE*)&One, 1 };
    assert(InstallFeature("shared storage", {
        Detour(action, &ReplaceOne, &first),
        { "write", true, &write, Apply, Undo },
        Require("readable operands", left && right),
        Require("same object", left == right)
    }) == expected);
    assert(creates - before == int(expected) && events == (expected ? "w" : ""));
    assert(One() == (expected ? 11 : 1) && Clock() == 13);
    printf("Storage %s: creates=%d writes=%zu clock=%d\n",
        !left ? "invalid" : expected ? "shared" : "equal copy", creates - before, events.size(), Clock());
    if (expected)
    {
        assert(MH_RemoveHook(action.at) == MH_OK);
        first = nullptr;
        events.clear();
    }
}

static void AttemptCall(bool verified, bool expected)
{
    const int before = creates;
    char write = 'w';
    Target action = { "action", "01", false, (BYTE*)&One, 1 };
    assert(InstallFeature("call destination", {
        Detour(action, &ReplaceOne, &first),
        { "write", true, &write, Apply, Undo },
        Require("expected call", verified)
    }) == expected);
    assert(creates - before == int(expected) && events == (expected ? "w" : ""));
    assert(One() == (expected ? 11 : 1) && Clock() == 13);
    if (expected)
    {
        assert(MH_RemoveHook(action.at) == MH_OK);
        first = nullptr;
        events.clear();
    }
}

int main()
{
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    TestTargets();
    sprintf_s(g_logPath, "features%zu.log", sizeof(void*) * 8);
    g_base = (BYTE*)GetModuleHandle(nullptr);
    g_imageSize = ((IMAGE_NT_HEADERS*)(g_base + ((IMAGE_DOS_HEADER*)g_base)->e_lfanew))->OptionalHeader.SizeOfImage;
    Target a = { "first", "01", false, (BYTE*)&One, 1 };
    Target b = { "second", "02", false, (BYTE*)&Two, 1 };
    Target independent = { "clock", "03", false, (BYTE*)&Clock, 1 };
    Target producer = { "producer", "00", true };
    assert(MH_Initialize() == MH_OK);
    assert(Hook(independent, &ReplaceClock, &timing) && Clock() == 13);
    for (int count : { 0, 2 })
    {
        producer.matches = count;
        Target unavailable = b;
        unavailable.matches = count;
        assert(!InstallFeature("pair", {
            Detour(a, &ReplaceOne, &first), Detour(unavailable, &ReplaceTwo, &second)
        }));
        assert(!InstallFeature("dependent", {
            Detour(a, &ReplaceOne, &first), Require(producer)
        }));
    }
    assert(!InstallFeature("derived", {
        Detour(a, &ReplaceOne, &first), Require("operand", AddressIn(a, 1) != nullptr)
    }));
    assert(creates == 1 && One() == 1);
    TestStorage(AttemptStorage);
    TestCalls(AttemptCall);
    printf("Native call destination checks passed (%zu-bit)\n", sizeof(void*) * 8);

    // The second creation collides with another feature. Its trampoline must survive.
    char x = 'x', y = 'y';
    assert(!InstallFeature("collision", {
        { "x", true, &x, Apply, Undo },
        Detour(a, &ReplaceOne, &first),
        { "y", true, &y, Apply, Undo },
        Detour(independent, &ReplaceClock, &timing)
    }));
    assert(events == "xyyx" && !first && One() == 1 && Clock() == 13);

    failEnable = b.at;
    assert(!InstallFeature("enable failure", {
        Detour(a, &ReplaceOne, &first), Detour(b, &ReplaceTwo, &second)
    }));
    assert(!first && !second && One() == 1 && Two() == 2 && Clock() == 13);

    failRemove = a.at;
    assert(!InstallFeature("cleanup failure", {
        { "x", true, &x, Apply, Undo },
        Detour(a, &ReplaceOne, &first), Detour(b, &ReplaceTwo, &second)
    }));
    assert(One() == 11 && Two() == 2 && events == "xyyxxx" && Clock() == 13);
    std::ifstream log(g_logPath);
    std::string lines((std::istreambuf_iterator<char>(log)), {});
    assert(lines.find("cleanup failure: rollback incomplete") != std::string::npos);
    assert(MH_RemoveHook(a.at) == MH_OK);
    failRemove = failEnable = nullptr;

    producer.matches = 1;
    producer.at = g_base;
    assert(InstallFeature("pair", {
        Require(producer), Require("data", producer.at[0] == 'M'),
        Detour(a, &ReplaceOne, &first), Detour(b, &ReplaceTwo, &second)
    }));
    assert(One() == 11 && Two() == 12 && Clock() == 13);
    assert(MH_Uninitialize() == MH_OK);
    printf("Native targets and features passed (%zu-bit)\n", sizeof(void*) * 8);
}
