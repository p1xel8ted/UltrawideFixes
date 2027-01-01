#pragma once
#include "FighterBounds.h"
#include "AssistEntry.h"

namespace AssistView
{
    using namespace LionUI;

    // Only the copy of the matrix sent to the scene changes. The fixed
    // transform, mesh, bones and gameplay launch are left at their real Y.
    struct Matrix { double m[4][4]; };
    using RenderMatrix = Matrix* (*)(BYTE*, Matrix*);
    constexpr DWORD TableRva = 0x95C7450;
    constexpr DWORD MatrixRva = 0x367F210;
    constexpr size_t RenderSlot = 0x7C8 / sizeof(void*);
    static void* table[0xEE8 / sizeof(void*)];

    struct Pose
    {
        BYTE* mesh;
        double y, z, shift;
    };
    static Pose active[4]{};
    static int count;
    static SRWLOCK lock = SRWLOCK_INIT;

    static Matrix* Render(BYTE* mesh, Matrix* out)
    {
        auto site = _ReturnAddress();
        auto result = reinterpret_cast<RenderMatrix>(g_base + MatrixRva)(mesh, out);
        // Only the renderer's primitive add and transform update calls.
        if (!out || result != out || (site != g_base + 0x273D1B0 && site != g_base + 0x2732F4E)) return result;
        AcquireSRWLockShared(&lock);
        for (int i = 0; i < count; ++i)
        {
            const auto& p = active[i];
            if (p.mesh == mesh && std::abs(p.y - out->m[3][1]) < 0.01 && std::abs(p.z - out->m[3][2]) < 0.01)
            {
                out->m[3][1] += p.shift;
                break;
            }
        }
        ReleaseSRWLockShared(&lock);
        return result;
    }

    // How far this mesh is drawn from its real place, for motion smoothing.
    static double Shift(BYTE* mesh)
    {
        for (int i = 0; i < count; ++i)
        {
            if (active[i].mesh == mesh) return active[i].shift;
        }
        return 0;
    }

    static bool Prepare()
    {
        if (table[RenderSlot] == reinterpret_cast<void*>(Render)) return true;
        // On Lion 1.3.3 only the active code pages are readable. Check the
        // entry and both ends of the mirrored mesh table before copying it.
        constexpr BYTE entry[] = { 0x4C,0x8B,0xDC,0x48,0x81,0xEC,0x98,0,0,0,0x0F,0x10,0xA1,0xE0,1,0,0 };
        if (!ReadableImageRange(TableRva, sizeof(table) + 8) || !ReadableImageRange(MatrixRva, sizeof(entry)) ||
            memcmp(g_base + MatrixRva, entry, sizeof(entry))) return false;
        auto source = reinterpret_cast<void**>(g_base + TableRva);
        if (source[0] != g_base + 0x52A66A0 || source[RenderSlot] != g_base + MatrixRva ||
            source[RenderSlot + 1] != g_base + 0x36C7130 || source[_countof(table) - 1] != g_base + 0x55F3940 ||
            source[_countof(table)] != g_base + 0x52A6780) return false;
        memcpy(table, source, sizeof(table));
        table[RenderSlot] = reinterpret_cast<void*>(Render);
        return true;
    }

    static void Restore(BYTE* mesh)
    {
        __try
        {
            if (Ref(mesh, 0) == reinterpret_cast<BYTE*>(table))
                InterlockedCompareExchangePointer(reinterpret_cast<void**>(mesh), g_base + TableRva, table);
        }
        __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            // The level released its components between views.
        }
    }

    static void Reset()
    {
        if (!count) return;
        AcquireSRWLockExclusive(&lock);
        while (count)
        {
            auto& slot = active[--count];
            Restore(slot.mesh);
            slot = {};
        }
        ReleaseSRWLockExclusive(&lock);
    }

    static double Fixed(BYTE* object, size_t offset)
    {
        return double(Read<int64_t>(object, offset)) / Lion::Unit;
    }

    static void Entry(BYTE* a, BYTE* camera, int width, int height)
    {
        if (!Live(a) || Read<BYTE>(a, 0x960) != 1) return;
        auto anim = Ref(a, 0x538);
        if (!Live(anim)) return;
        const int frame = Read<int>(anim, 0x250);
        if (frame < 0 || frame >= 5) return;
        auto script = Ref(anim, 0x200);
        if (!Is(script, "glb_atk_ast_enter_1_C") && !Is(script, "glb_atk_ast_enter_2_C")) return;
        auto team = Ref(a, 0x978), movement = Ref(a, 0x7C8), scene = Ref(a, 0x490);
        if (!Live(team) || Ref(team, 0x4C8) == a || !Live(movement) || !Live(scene)) return;
        const auto shift = Lion::AssistShift(Fixed(scene, 0x2D0), Fixed(movement, 0x2B0), frame,
            Fixed(camera, 0xC50), Fixed(camera, 0xC98), width, height);
        if (!shift) return;

        // Skip skins with separately rendered parts. Moving just one mesh
        // would detach them from the fighter.
        auto mesh = Ref(a, 0x548), visuals = Ref(a, 0x578);
        if (!Is(mesh, "LionMirroredSkeletalMeshComponent") || Ref(mesh, 0x20) != a ||
            !Live(visuals) || Read<int>(visuals, 0x1C0) != 1 || Ref(Ref(visuals, 0x1B8), 0) != mesh ||
            Ref(mesh, 0) != g_base + TableRva || !Prepare()) return;
        const Pose pose{ mesh, Read<double>(mesh, 0x1F8), Read<double>(mesh, 0x200), shift };
        AcquireSRWLockExclusive(&lock);
        __try
        {
            if (count < int(_countof(active)) &&
                InterlockedCompareExchangePointer(reinterpret_cast<void**>(mesh), table, g_base + TableRva) == g_base + TableRva)
                active[count++] = pose;
        }
        __finally
        {
            ReleaseSRWLockExclusive(&lock);
        }
    }

    static void Update(BYTE* player, int width, int height)
    {
        if (!enabled || width * 9 <= height * 16) return;
        __try
        {
            auto manager = GameManager(player);
            if (!manager || !FighterBounds::PlayingLocally(Ref(Ref(player, 0x78), 0x80), manager)) return;
            auto camera = Ref(Ref(manager, 0x720), 0x2868);
            if (!Is(camera, "GameplayCamera_C") && !Is(camera, "TeamfightModeGameplayCamera_C")) return;
            auto actors = Ref(manager, 0xAE8);
            int n = Read<int>(manager, 0xAF0);
            if (!actors || n < 2 || n > 16 || n > Read<int>(manager, 0xAF4)) return;
            for (int i = 0; i < n && count < int(_countof(active)); ++i)
                Entry(Ref(actors, 8 * i), camera, width, height);
        }
        __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            Reset();
        }
    }
}
