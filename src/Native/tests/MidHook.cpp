#include "MinHook.h"
#include "../NativeFix.h"
#include "../NativeMidHook.h"
#ifdef NDEBUG
#error This fixture needs assertions enabled.
#endif
#include <cassert>

extern "C" int Viewport();
extern "C" int TestWidth();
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

int main()
{
    g_base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    strcpy_s(g_logPath, "test.log");
    Target viewport{"viewport", "B8 78 56 34 12 05 44 33 22 11 C3"};
    Target width{"width", "B8 47 38 29 10 C3"};
    Target* targets[]{&viewport, &width};
    FindTargets(targets, _countof(targets));
    assert(Found(viewport) && Found(width));
    constexpr int baseline = 0x12345678 + 0x11223344;
    assert(Viewport() == baseline);
    assert(MH_Initialize() == MH_OK);
    assert(Hook(width, Wider, &originalWidth));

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
