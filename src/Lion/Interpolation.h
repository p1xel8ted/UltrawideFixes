#pragma once
#include <unordered_map>
#include <vector>
#include "Blend.h"
#include "Pacing.h"
#include "AssistView.h"
#include "Particles.h"

// Draws the moments between two fight updates. Only what the renderer is given
// changes. The fight's own positions, poses and timing are left alone.
namespace Interpolation
{
    using namespace LionUI;
    using Lion::Transform;
    using Lion::Vec;

    using ViewPoint = void (*)(BYTE*, BYTE*);
    using Refresh = void (*)(BYTE*);
    using Flush = void (*)(BYTE*);
    constexpr DWORD ViewPointRva = 0x39C88A0;
    constexpr DWORD RefreshRva = 0x35FCFC0;   // UActorComponent::DoDeferredRenderUpdates_Concurrent
    constexpr DWORD FlushRva = 0x39A7540;     // UWorld::SendAllEndOfFrameUpdates
    constexpr DWORD FrameRva = 0xAF48540;
    constexpr DWORD WorldRva = 0xB1DDC68;
    constexpr DWORD ObjectsRva = 0xB057E20;
    constexpr DWORD BeforeSendRva = 0xAC09EF0;    // FWorldDelegates::OnWorldPreSendAllEndOfFrameUpdates
    constexpr DWORD NiagaraCallRva = 0x926E8C0;   // Niagara's own entry in that list

    // Further than anything travels in one update, so it was moved there.
    constexpr double PlaceLimit = 300;
    constexpr double JumpLimit = 90;     // out of standing still
    constexpr double BoneLimit = 80;
    constexpr int MaxBones = 2048;
    constexpr int FaultLimit = 3;

    // True while the scene's own view is being built.
    static bool scene;

    static bool active;
    static Lion::Clock clock;
    static Lion::Phase phase;
    static uint64_t engineFrame;
    static int matchIndex;
    static DWORD matchNumber;
    static int update;

    static struct
    {
        unsigned pictures, between, camera, parts, poses, emitters, cuts, live, early;
    } count;

    struct Camera
    {
        Vec place, turn;
        float fov[2], width;
        double shift[2], extra[3];

        static Camera Read(BYTE* view)
        {
            Camera c;
            memcpy(&c.place, view, 48);
            memcpy(c.fov, view + 0x30, 12);
            memcpy(c.shift, view + 0x7D0, 16);
            memcpy(c.extra, view + 0x850, 24);
            return c;
        }
        void Write(BYTE* view) const
        {
            memcpy(view, &place, 48);
            memcpy(view + 0x30, fov, 12);
            memcpy(view + 0x7D0, shift, 16);
            memcpy(view + 0x850, extra, 24);
        }
        bool operator==(const Camera& c) const { return !memcmp(&place, &c.place, 48) && !memcmp(fov, c.fov, 12) &&
            !memcmp(shift, c.shift, 16) && !memcmp(extra, c.extra, 24); }
    };

    inline Camera Mix(const Camera& a, const Camera& b, double t)
    {
        Camera c = b;
        c.place = Lion::Mix(a.place, b.place, t);
        c.turn = { Lion::AngleMix(a.turn.x, b.turn.x, t), Lion::AngleMix(a.turn.y, b.turn.y, t), Lion::AngleMix(a.turn.z, b.turn.z, t) };
        for (int i = 0; i < 2; ++i) c.fov[i] = float(Lion::Mix(a.fov[i], b.fov[i], t));
        c.width = float(Lion::Mix(a.width, b.width, t));
        for (int i = 0; i < 2; ++i) c.shift[i] = Lion::Mix(a.shift[i], b.shift[i], t);
        for (int i = 0; i < 3; ++i) c.extra[i] = Lion::Mix(a.extra[i], b.extra[i], t);
        return c;
    }

    inline bool Cut(const Camera& a, const Camera& b)
    {
        const Vec d{ std::remainder(b.turn.x - a.turn.x, 360.0), std::remainder(b.turn.y - a.turn.y, 360.0),
            std::remainder(b.turn.z - a.turn.z, 360.0) };
        return !((b.place - a.place).length() <= 200) || !(d.length() <= 15) ||
            !(std::abs(b.fov[0] - a.fov[0]) <= 10);
    }

    static Camera before, now, live;
    static bool cameraReady, cameraMoves, cameraCut;

    // One thing the renderer draws, with its last two fight updates.
    struct Part
    {
        int index;
        BYTE* type;
        Transform from, to;
        std::vector<Transform> pose[2], mixed;
        uint64_t picture;  // the last picture it was read for
        int seen;          // the last fight update it was read on
        int liveUntil;     // moves by itself between updates
        int burnsUntil;    // its particles do, wherever it is
        int64_t clock;     // how long its effect has been playing
        double went;       // how far it moved last time, below zero if unknown
        bool skinned, effect, pooled, widget, moving, shifted, cut;
        std::vector<Particles::History> emitters;
    };
    static std::unordered_map<BYTE*, Part> parts;
    static std::vector<BYTE*> moving, effects;

    // Some stages film themselves for a mirror or a screen, and the engine then
    // sends everything before the picture is built. These are what it sent.
    struct Early { BYTE* p; int index; BYTE* type; };
    static std::vector<Early> early;
    static uint64_t drawn;

    static bool Inherits(BYTE* object, const char* name)
    {
        auto type = Ref(object, 0x10);
        for (int i = 0; type && i < 12; ++i, type = Ref(type, 0x40))
        {
            if (Named(type, name)) return true;
        }
        return false;
    }

    static bool Drawn(BYTE* p)
    {
        // Registered, with something in the renderer, and not being rebuilt.
        return Live(p) && (Read<BYTE>(p, 0x88) & 0x87) == 3;
    }

    // Parts are remembered between pictures, so ask the game's object list
    // before touching one again.
    static BYTE* Object(int index)
    {
        auto chunks = Ref(g_base, ObjectsRva);
        if (!chunks || index <= 0 || index >= Read<int>(g_base, ObjectsRva + 0x14)) return nullptr;
        return Ref(Ref(chunks, 8 * (size_t(index) >> 16)), 24 * (size_t(index) & 65535));
    }

    static bool Exists(BYTE* p, int index, BYTE* type)
    {
        return Object(index) == p && Read<int>(p, 0xC) == index && Ref(p, 0x10) == type;
    }

    struct Bones { BYTE** data; int count; };
    static Bones Pose(BYTE* mesh)
    {
        const int read = Read<int>(mesh, 0x620);
        if (read < 0 || read > 1) return {};
        auto array = mesh + 0x5D8 + 16 * read;
        const int n = Read<int>(array, 8);
        if (!Ref(array, 0) || n < 1 || n > MaxBones) return {};
        return { reinterpret_cast<BYTE**>(array), n };
    }

    static bool PoseCut(const std::vector<Transform>& a, const std::vector<Transform>& b)
    {
        if (a.size() != b.size()) return true;
        size_t jumped = 0;
        for (size_t i = 0; i < a.size(); ++i)
        {
            if (Lion::Cut(a[i], b[i], BoneLimit) || Lion::Turned(a[i].rotation, b[i].rotation)) ++jumped;
        }
        return jumped * 4 > a.size();
    }

    static void Hold(Part& part)
    {
        part.from = part.to;
        if (part.skinned) part.pose[0] = part.pose[1];
        for (auto& emitter : part.emitters) emitter.Hold();
    }

    static void Free(Part& part, int& until)
    {
        if (until < update) ++count.live;
        until = update + 30;
        part.emitters.clear();
    }

    // Hair and cloth move on every picture while the body under them waits for
    // the fight. They are all read together, once per update.
    static bool OnFighter(BYTE* p)
    {
        for (int i = 0; i < 8 && p; ++i, p = Ref(p, 0xB0))
        {
            auto found = parts.find(p);
            if (found != parts.end() && found->second.skinned) return true;
        }
        return false;
    }

    static void Track(BYTE* p)
    {
        if (!Drawn(p)) return;
        auto& part = parts[p];
        auto place = Read<Transform>(p, 0x1D0);
        place.position.y += AssistView::Shift(p);
        const bool fresh = part.index != Read<int>(p, 0xC) || part.type != Ref(p, 0x10);
        if (fresh)
        {
            // Another object in the same place. It may already be in the list.
            const bool listed = part.moving;
            part = {};
            part.moving = listed;
            part.index = Read<int>(p, 0xC);
            part.type = Ref(p, 0x10);
            part.skinned = Inherits(p, "SkinnedMeshComponent");
            part.effect = Inherits(p, "NiagaraComponent");
            part.pooled = Inherits(p, "LionNiagaraComponent");
            part.widget = Inherits(p, "WidgetComponent");
            part.liveUntil = part.burnsUntil = -1;
        }
        else if (part.picture == engineFrame) return;
        part.picture = engineFrame;
        // Sparks and dust are used again for the next hit, somewhere else and from
        // the start.
        const auto time = part.pooled ? Read<int64_t>(p, 0x7C0) : 0;
        const bool again = time < part.clock;
        part.clock = time;
        if (again) part.emitters.clear();
        if (part.effect && part.liveUntil < update && part.burnsUntil < update) effects.push_back(p);
        if (!fresh && !phase.step)
        {
            if (place == part.to || OnFighter(p)) return;
            // Health bars shake with the camera, so they are blended when it is.
            if (part.widget && cameraMoves && phase.t < 1) return;
            // It already moves on its own between updates.
            if (!part.widget) Free(part, part.liveUntil);
        }
        const Bones bones = part.skinned ? Pose(p) : Bones{};
        const auto* data = bones.count ? reinterpret_cast<Transform*>(*bones.data) : nullptr;
        if (fresh || again || !phase.step || part.liveUntil >= update)
        {
            part.to = place;
            part.went = -1;
            if (part.skinned) part.pose[1].assign(data, data + bones.count);
            Hold(part);
            part.seen = update;
            // The engine is about to send the real one.
            part.shifted = false;
            return;
        }
        part.from = part.to;
        part.to = place;
        if (part.skinned)
        {
            part.pose[0].swap(part.pose[1]);
            part.pose[1].assign(data, data + bones.count);
        }
        // Fast things are already moving fast. A far move from nothing is a jump,
        // except for the health bars, which go wherever the camera goes.
        const double gone = (part.to.position - part.from.position).length();
        const double lately = part.seen < update - 1 ? 0 : part.went;
        const bool jump = !part.widget && gone > JumpLimit && lately >= 0 && lately < gone / 4;
        part.went = gone;
        part.seen = update;
        part.cut = jump || Lion::Cut(part.from, part.to, PlaceLimit) ||
            (part.skinned && (Lion::Turned(part.from.rotation, part.to.rotation) || PoseCut(part.pose[0], part.pose[1])));
        if (!part.moving)
        {
            part.moving = true;
            moving.push_back(p);
        }
    }

    static bool ParentCut(BYTE* p)
    {
        for (int i = 0; i < 8 && p; ++i, p = Ref(p, 0xB0))
        {
            auto found = parts.find(p);
            if (found != parts.end() && found->second.seen == update && found->second.cut) return true;
        }
        return false;
    }

    template<typename Use>
    static void Waiting(BYTE* world, Use use)
    {
        for (size_t list : { size_t(712), size_t(728) })
        {
            auto data = Ref(world, list);
            const int n = Read<int>(world, list + 8);
            for (int i = 0; data && i < n && i < 16384; ++i)
            {
                auto p = Ref(data, 8 * i);
                if (p) use(p);
            }
        }
    }

    static void NoteEarly(BYTE* world)
    {
        // After the picture is built this is only the engine's usual send.
        if (!active || drawn == Read<uint64_t>(g_base, FrameRva) || world != Ref(g_base, WorldRva)) return;
        Waiting(world, [](BYTE* p) { early.push_back({ p, Read<int>(p, 0xC), Ref(p, 0x10) }); });
    }

    using BeforeSend = bool (*)(BYTE*, BYTE*);
    static BeforeSend niagaraCall;
    static bool OnBeforeSend(BYTE* self, BYTE* world)
    {
        NoteEarly(world);
        return niagaraCall(self, world);
    }

    static void WatchSends()
    {
        static bool tried;
        static BYTE* table[13];
        if (tried) return;
        tried = true;
        auto list = Ref(g_base, BeforeSendRva);
        const int n = list ? Read<int>(g_base, BeforeSendRva + 8) : 0;
        for (int i = 0; i < n && i < 64; ++i)
        {
            auto entry = Ref(list, 16 * i);
            if (!entry || !Read<int>(list, 16 * i + 8) || Ref(entry, 0) != g_base + NiagaraCallRva) continue;
            memcpy(table, g_base + NiagaraCallRva, sizeof(table));
            niagaraCall = reinterpret_cast<BeforeSend>(table[12]);
            table[12] = reinterpret_cast<BYTE*>(OnBeforeSend);
            *reinterpret_cast<BYTE***>(entry) = table;
            Log("Motion smoothing watches for stages that draw themselves early (entry %d of %d).", i + 1, n);
            return;
        }
        Log("Motion smoothing found no Niagara entry among %d. On stages that draw themselves early only the camera is smoothed.", n);
    }

    static void Collect(BYTE* world)
    {
        if (phase.step)
        {
            ++update;
            for (auto p : moving) Hold(parts[p]);
        }
        count.early += unsigned(early.size());
        for (const auto& e : early)
        {
            if (Exists(e.p, e.index, e.type)) Track(e.p);
        }
        early.clear();
        Waiting(world, Track);
        if (!phase.step) return;
        // The health bars hang in front of the camera, so nothing is blended
        // across a camera cut.
        for (auto p : moving)
        {
            auto& part = parts[p];
            if (part.seen == update && (cameraCut || ParentCut(p)))
            {
                Hold(part);
                ++count.cuts;
            }
        }
    }

    // What was changed in the game's own objects while the renderer reads them.
    struct Loan
    {
        BYTE* p;
        Transform place;
        BYTE bounds[56];
        bool widget;
    };
    struct Swap { BYTE** at; BYTE* real; };
    static std::vector<Loan> loans;
    static std::vector<Swap> swaps;

    static void Put(BYTE** at, void* ours)
    {
        swaps.push_back({ at, *at });
        *at = static_cast<BYTE*>(ours);
    }

    // The HUD places its markers after the picture is drawn, so those keep the
    // blended place until the next one.
    struct Marker { BYTE* p; int index; BYTE* type; Transform real, ours; };
    static std::vector<Marker> markers;

    static void ReturnMarkers()
    {
        for (const auto& m : markers)
        {
            if (Exists(m.p, m.index, m.type) && Read<Transform>(m.p, 0x1D0) == m.ours)
                *reinterpret_cast<Transform*>(m.p + 0x1D0) = m.real;
        }
        markers.clear();
    }

    // The mesh whose pose this one follows, if it has one.
    static const Part* Leader(BYTE* mesh)
    {
        auto found = parts.find(Object(Read<int>(mesh, 0x578)));
        return found == parts.end() || !found->second.moving ? nullptr : &found->second;
    }

    static BYTE* System(BYTE* effect)
    {
        auto leader = Read<BYTE>(effect, 0x68C) & 0x80 ? Ref(effect, 0x780) : nullptr;
        return Ref(Ref(leader ? leader : effect, 0x620), 0x30);
    }

    struct Emitters { BYTE* data; int count; };
    static Emitters Playing(BYTE* effect)
    {
        auto system = System(effect);
        auto data = Ref(system, 0x108);
        const int n = data ? Read<int>(system, 0x110) : 0;
        return { data, n > 0 && n <= 64 ? n : 0 };
    }

    static bool Sample(BYTE* effect, Part& part)
    {
        const auto list = Playing(effect);
        part.emitters.resize(list.count);
        bool changed = false;
        for (size_t i = 0; i < part.emitters.size(); ++i)
        {
            auto emitter = Ref(list.data, 16 * i);
            if (emitter && Particles::Sample(part.emitters[i], emitter, phase.step)) changed = true;
        }
        return changed;
    }

    static bool Still(BYTE* p, const Part& part)
    {
        if (!phase.blend) return true;
        if (!(part.from == part.to) || !(part.pose[0] == part.pose[1])) return false;
        for (const auto& emitter : part.emitters)
        {
            if (emitter.moves) return false;
        }
        const auto* leader = part.skinned ? Leader(p) : nullptr;
        return !leader || leader->pose[0] == leader->pose[1];
    }

    static void Lend(BYTE* p, Part& part)
    {
        Loan loan{ p, Read<Transform>(p, 0x1D0), {}, part.widget };
        memcpy(loan.bounds, p + 0xF0, sizeof(loan.bounds));
        BYTE dirty = part.effect ? 3 : 1;
        if (part.skinned)
        {
            const Bones bones = Pose(p);
            const size_t n = part.pose[1].size();
            dirty |= 2;
            if (n && size_t(bones.count) == n && part.pose[0].size() == n)
            {
                part.mixed.resize(n);
                for (size_t i = 0; i < n; ++i)
                {
                    const auto &a = part.pose[0][i], &b = part.pose[1][i];
                    part.mixed[i] = a == b || Lion::Cut(a, b, BoneLimit) ? b : Lion::Mix(a, b, phase.t);
                }
                Put(bones.data, part.mixed.data());
                ++count.poses;
            }
            // Each picture needs its own revision, or the renderer measures its
            // motion from the wrong pose.
            if (Read<DWORD>(p, 0x62C) != DWORD(engineFrame))
            {
                const auto revision = Read<DWORD>(p, 0x628);
                *reinterpret_cast<DWORD*>(p + 0x624) = revision;
                *reinterpret_cast<DWORD*>(p + 0x628) = revision + 1;
                *reinterpret_cast<DWORD*>(p + 0x62C) = DWORD(engineFrame);
            }
        }
        const auto list = part.effect ? Playing(p) : Emitters{};
        for (size_t i = 0; i < part.emitters.size() && i < size_t(list.count); ++i)
        {
            const auto& emitter = part.emitters[i];
            // It may have finished since it was last read.
            if (Ref(Ref(list.data, 16 * i), 0x10) != emitter.set) continue;
            if (auto blended = Particles::Blended(emitter, phase.t))
            {
                Put(reinterpret_cast<BYTE**>(emitter.set + 0x78), blended);
                ++count.emitters;
            }
        }
        *reinterpret_cast<Transform*>(p + 0x1D0) = Lion::Mix(part.from, part.to, phase.t);
        ++count.parts;
        p[0x89] |= dirty;
        loans.push_back(loan);
    }

    static void Return()
    {
        for (auto swap = swaps.rbegin(); swap != swaps.rend(); ++swap) *swap->at = swap->real;
        swaps.clear();
        for (auto& loan : loans)
        {
            auto& place = *reinterpret_cast<Transform*>(loan.p + 0x1D0);
            memcpy(loan.p + 0xF0, loan.bounds, sizeof(loan.bounds));
            if (loan.widget && !(place == loan.place))
                markers.push_back({ loan.p, Read<int>(loan.p, 0xC), Ref(loan.p, 0x10), loan.place, place });
            else
                place = loan.place;
        }
        loans.clear();
        Particles::Settle();
    }

    static void Choose(bool effect)
    {
        size_t kept = 0;
        for (auto p : moving)
        {
            auto& part = parts[p];
            if (part.effect != effect)
            {
                moving[kept++] = p;
                continue;
            }
            const bool exists = Exists(p, part.index, part.type) && Drawn(p);
            const bool still = !exists || Still(p, part);
            if (!exists || (still && !part.shifted))
            {
                part.moving = part.shifted = false;
                continue;
            }
            moving[kept++] = p;
            if (still) Hold(part);
            Lend(p, part);
            part.shifted = !still;
        }
        moving.resize(kept);
    }

    static void Send(bool effect)
    {
        __try
        {
            Choose(effect);
            for (size_t i = 0, n = loans.size(); i < n; ++i)
            {
                auto p = loans[i].p;
                reinterpret_cast<Refresh>(g_base + RefreshRva)(p);
                p[0x89] &= ~3;
            }
        }
        __finally
        {
            Return();
        }
    }

    static void Forget()
    {
        parts.clear();
        moving.clear();
        effects.clear();
        early.clear();
        cameraReady = false;
        clock = {};
        phase = {};
    }

    static void Report()
    {
        if (count.pictures)
        {
            Log("Motion smoothing drew %u pictures, %u of them between fight updates. It blended the camera %u times, "
                "%u places, %u poses and %u particle emitters, skipped %u jumps and left %u self-moving parts alone. %u parts were sent early.",
                count.pictures, count.between, count.camera, count.parts, count.poses, count.emitters, count.cuts, count.live, count.early);
        }
        count = {};
    }

    static void Begin(BYTE* player)
    {
        const auto engine = Read<uint64_t>(g_base, FrameRva);
        if (engine == engineFrame) return;
        engineFrame = engine;
        ReturnMarkers();
        auto manager = GameManager(player);
        const bool was = active;
        active = Pacing::Update(player, manager);
        if (!active)
        {
            phase = {};
            if (was) Report();
            return;
        }
        WatchSends();
        if (Read<int>(manager, 0xC) != matchIndex || Read<DWORD>(manager, 0x1C) != matchNumber)
        {
            matchIndex = Read<int>(manager, 0xC);
            matchNumber = Read<DWORD>(manager, 0x1C);
            Forget();
        }
        phase = clock.Next(Read<int>(manager, 0x4F0), Read<double>(manager, 0x910));
        ++count.pictures;
        if (!phase.step) ++count.between;
    }

    static void Aim(BYTE* view, bool first)
    {
        const auto real = Camera::Read(view);
        if (first)
        {
            if (phase.step)
            {
                before = now;
                now = real;
                cameraCut = cameraReady && Cut(before, now);
                cameraMoves = cameraReady && !cameraCut;
                cameraReady = true;
            }
            else if (!(real == now) && (phase.t >= 1 || Cut(now, real)))
            {
                // The fight stopped, or the camera went somewhere else. Smaller
                // moves are a shake or a bone settling, and wait for the next update.
                now = real;
                cameraMoves = false;
            }
            live = real;
        }
        if (!phase.blend || !cameraMoves || !(real == live) || (before == now && real == now)) return;
        Mix(before, now, phase.t).Write(view);
        if (first) ++count.camera;
    }

    static void View(BYTE* player, BYTE* view)
    {
        reinterpret_cast<ViewPoint>(g_base + ViewPointRva)(player, view);
        const bool first = scene && Read<uint64_t>(g_base, FrameRva) != engineFrame;
        if (scene) Begin(player);
        // Widgets placed after this picture use the same view. The fight's
        // next update starts a new frame and gets the real one.
        if (active && Read<uint64_t>(g_base, FrameRva) == engineFrame) Aim(view, first);
    }

    // Where a bad read happened, for the log.
    static const char* doing;
    static char fault[160];

    static int Caught(EXCEPTION_POINTERS* e)
    {
        const auto& r = *e->ExceptionRecord;
        if (r.ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
        HMODULE module = nullptr;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            static_cast<const char*>(r.ExceptionAddress), &module);
        const auto at = static_cast<BYTE*>(r.ExceptionAddress) - reinterpret_cast<BYTE*>(module);
        sprintf_s(fault, "%s while %s, %s 0x%llX", module == reinterpret_cast<HMODULE>(g_base) ? "game" : "fix", doing,
            r.ExceptionInformation[0] ? "writing" : "reading", static_cast<unsigned long long>(r.ExceptionInformation[1]));
        const size_t n = strlen(fault);
        sprintf_s(fault + n, sizeof(fault) - n, ", code offset 0x%llX", static_cast<unsigned long long>(at));
        return EXCEPTION_EXECUTE_HANDLER;
    }

    static void Work()
    {
        auto world = Ref(g_base, WorldRva);
        if (!world) return;
        doing = "reading the scene";
        Collect(world);
        doing = "sending places and poses";
        Send(false);
        // Effects finish their own work inside the engine's usual send.
        bool any = !effects.empty();
        for (auto p : moving) any = any || parts[p].effect;
        if (!any) return;
        doing = "waiting for effects";
        reinterpret_cast<Flush>(g_base + FlushRva)(world);
        doing = "reading particles";
        for (auto p : effects)
        {
            auto& part = parts[p];
            if (Sample(p, part) && !phase.step) Free(part, part.burnsUntil);
        }
        effects.clear();
        doing = "sending particles";
        Send(true);
    }

    static void Draw()
    {
        static int faults;
        if (drawn == engineFrame || faults > FaultLimit) return;
        drawn = engineFrame;
        if (!active && moving.empty()) return;
        __try
        {
            // The last picture after smoothing stops puts everything back.
            Work();
        }
        __except (Caught(GetExceptionInformation()))
        {
            ++faults;
            Log("Motion smoothing lost track of the scene and %s (%d): %s.", faults > FaultLimit ? "stopped" : "started again", faults, fault);
            Forget();
        }
        if (!active) Forget();
    }
}
