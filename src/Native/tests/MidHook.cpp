#include "MinHook.h"
#include "../NativeFix.h"
#include "../NativeMidHook.h"
#ifdef NDEBUG
#error This fixture needs assertions enabled.
#endif
#include <cassert>
#include <cstdio>

extern "C" int Viewport();
extern "C" int TestWidth();
extern "C" void TestXmm();
extern "C" { float XmmResult[2]; }
static int (*originalWidth)();
static int Wider() { return originalWidth() + 1; }
static void Adjust(safetyhook::Context& context)
{
#ifdef _WIN64
    context.rax += 7;
#else
    context.eax += 7;
#endif
}

static void AdjustXmm(safetyhook::Context& context) noexcept
{
    context.xmm0.f32[0] += 10.0f;
}

static void CheckXmm(const char* phase, float expected)
{
    XmmResult[0] = XmmResult[1] = 0.0f;
    TestXmm();
    const int width = TestWidth();
    std::printf("XMM %s: value=%.1f sentinel=%.1f width=0x%08X\n",
        phase, XmmResult[0], XmmResult[1], static_cast<unsigned>(width));
    assert(XmmResult[0] == expected && XmmResult[1] == 42.0f);
    assert(width == 0x10293848);
}

static void TestXmmHook(const Target& target)
{
    NativeMidHook owner;
    constexpr ptrdiff_t storeOffset = 3; // Skip unpcklps.
    CheckXmm("before install", 1.0f);
    assert(owner.Install(target, storeOffset, AdjustXmm));
    CheckXmm("installed", 11.0f);
    assert(owner.Uninstall());
    CheckXmm("after explicit removal", 1.0f);

    NativeMidChange step{owner, target, storeOffset, AdjustXmm};
    bool reached = false;
    NativeChange failure{"forced failure", true, &reached,
        [](void* state) {
            CheckXmm("before forced failure", 11.0f);
            *static_cast<bool*>(state) = true;
            return false;
        }, [](void*) { return true; }};
    assert(!InstallFeature("XMM rollback", {step.Change(), failure}));
    assert(reached);
    CheckXmm("after rollback", 1.0f);
}

int main()
{
    g_base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    strcpy_s(g_logPath, "test.log");
    Target viewport{"viewport", "B8 78 56 34 12 05 44 33 22 11 C3"};
    Target width{"width", "B8 47 38 29 10 C3"};
    // unpcklps xmm0, xmm1 followed by movlps [absolute (x86) or RIP-relative (x64)], xmm0.
    Target xmm{"XMM store", "0F 14 C1 0F 13 05 ?? ?? ?? ?? C3"};
    Target* targets[]{&viewport, &width, &xmm};
    FindTargets(targets, _countof(targets));
    assert(Found(viewport) && Found(width) && Found(xmm));
    constexpr int baseline = 0x12345678 + 0x11223344;
    assert(Viewport() == baseline);
    assert(MH_Initialize() == MH_OK);
    assert(Hook(width, Wider, &originalWidth));
    TestXmmHook(xmm);

    NativeMidHook owner;
    Target bad = viewport;
    bad.matches = 0;
    assert(!owner.Install(bad, 5, Adjust));
    bad.matches = 2;
    assert(!owner.Install(bad, 5, Adjust));
    bad = viewport;
    bad.inData = true;
    assert(!owner.Install(bad, 5, Adjust));
    bad = viewport;
    bad.at = g_base + g_imageSize;
    assert(!owner.Install(bad, 5, Adjust));
    bad.at = g_base;
    assert(!owner.Install(bad, 5, Adjust));
    assert(!owner.Install(viewport, 5, nullptr));
    assert(!owner.Install(viewport, -1, Adjust));
    assert(!owner.Install(viewport, 2, Adjust));
    assert(!owner.Install(viewport, 11, Adjust));
    assert(!owner.Install(viewport, PTRDIFF_MAX, Adjust));
    bad = viewport;
    bad.bytes = "B8 78 56 34 12 05 44 33 22";
    assert(!owner.Install(bad, 5, Adjust));
    assert(Viewport() == baseline && TestWidth() == 0x10293848);

#if __has_include("../NativeFeature.h")
    NativeMidChange step{owner, viewport, 5, Adjust};
    NativeChange failure{"later step", true, nullptr,
        [](void*) { assert(Viewport() == baseline + 7); return false; }, [](void*) { return true; }};
    assert(!InstallFeature("rollback", {step.Change(), failure}));
    assert(Viewport() == baseline && TestWidth() == 0x10293848);
    assert(InstallFeature("independent", {step.Change()}));
    assert(Viewport() == baseline + 7 && owner.Uninstall());
#endif

    for (int i = 0; i < 2; ++i)
    {
        assert(owner.Install(viewport, 5, Adjust));
        assert(!owner.Install(viewport, 5, Adjust));
        NativeMidHook other;
        assert(!other.Install(viewport, 5, Adjust));
        assert(Viewport() == baseline + 7 && TestWidth() == 0x10293848);
        assert(owner.Uninstall() && owner.Uninstall());
        assert(Viewport() == baseline && TestWidth() == 0x10293848);
    }
    assert(MH_RemoveHook(width.at) == MH_OK);
    assert(MH_Uninitialize() == MH_OK);
    assert(TestWidth() == 0x10293847);
}
