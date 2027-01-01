#pragma once
#include <atomic>
#include <cmath>
#include <unordered_map>
#include <vector>
#include <DirectXMath.h>

// Whether this world is a fight played offline.
static bool LocalFight(BYTE* world);

// The game moves a fight on by one step for every frame it draws, so drawing faster plays it faster.
// Here the world keeps its 60 steps a second. The frames in between draw the last two steps blended
// together. Only the copies handed to the renderer change, never the fight.
namespace Battle
{
    using namespace DirectX;

    static Target WorldTick = { "world update", "48 8B C4 55 53 56 57 41 54 41 55 41 56 41 57 48 8D A8 ? ? ? ? 48 81 EC E8 01 00 00 0F 29 70 ? 48 8B F9" };
    static Target SendChanges = { "changes sent", "48 89 5C 24 ? 55 56 57 41 54 41 56 48 8D 6C 24 ? 48 81 EC 70 01 00 00" };
    static Target UpdateTransform = { "part moved", "40 55 53 57 48 8D AC 24 ? ? ? ? 48 81 EC 90 03 00 00" };
    static Target AddPart = { "part added", "40 55 53 56 57 41 57 48 8D AC 24 ? ? ? ? 48 81 EC 90 03 00 00" };
    static Target RemovePart = { "part removed", "40 53 48 83 EC 50 48 8B 82 ? ? ? ? 48 8B D9 48 85 C0 0F 84 ? ? ? ? 48 89 74 24" };
    static Target RenderMatrix = { "part position", "48 83 EC 18 0F 10 89 ? ? ? ? 48 8B C2" };
    static Target SendPose = { "pose sent", "41 56 48 81 EC 90 00 00 00 4C 8B F1 E8" };
    static Target BoneMatrices = { "bone positions", "48 89 5C 24 ? 4C 89 44 24 ? 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 50 48 8B B2" };
    static Target ViewFamily = { "picture time", "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 83 EC 20 C7 41" };
    static Target Present = { "show picture", "48 89 5C 24 ? 55 56 57 48 81 EC B0 00 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 ? ? ? ? 33 F6" };

    static Target DrawnText = { "text and icons drawn", "44 89 3D ? ? ? ? 48 8D 05 ? ? ? ? 4C 89 3D ? ? ? ? 48 8D 0D ? ? ? ? 48 89 05 ? ? ? ? FF 15" };

    static Target SceneView = { "picture view", "4C 8B DC 55 53 49 8D AB ? ? ? ? 48 81 EC 18 0E 00 00" };
    static Target StageClock = { "stage clock", "49 8B 4F 30 48 8B 01 FF 90 ? ? ? ? 48 89 83 ? ? ? ? 48 8D 83" };
    static Target StageClockUsed = { "stage clock drawn", "8B 41 40 89 86 ? ? ? ? 8B 41 44 89 86 ? ? ? ? 8B 41 44 89 86 ? ? ? ? F3 0F 10 41 48" };

    static Target SendEffect = { "effect sent", "48 89 5C 24 ? 48 89 74 24 ? 55 57 41 56 48 8D 6C 24 ? 48 81 EC 10 01 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 48 8B D9" };
    static Target CopyParticles = { "particles copied", "48 8B C4 55 56 57 48 83 EC 50" };
    static Target CopyMeshes = { "mesh particles copied", "48 89 5C 24 ? 48 89 6C 24 ? 57 48 83 EC 30 48 8B DA 48 8B F9 E8 ? ? ? ? 84 C0 0F 84" };
    static Target GpuPacket = { "GPU particles sent", "48 8B C4 55 56 41 54 41 56 48 8D A8" };
    static Target GpuTiming = { "GPU particle times", "F3 44 0F 11 8B F8 00 00 00 89 BB FC 00 00 00 F3 0F 10 86 90 02 00 00 F3 0F 58 86 94 02 00 00 F3 0F 11 83 00 01 00 00 C7 83 04 01 00 00 01 00 00 00" };
    static Target GpuElapsed = { "GPU particle step", "8B 86 90 02 00 00 89 83 08 01 00 00 48 8D 43 70" };

    static void (*worldTick)(BYTE*, int, float);
    static void (*sendChanges)(BYTE*);
    static void (*updateTransform)(BYTE*, BYTE*);
    static void (*addPart)(BYTE*, BYTE*);
    static void (*removePart)(BYTE*, BYTE*);
    static XMFLOAT4X4* (*renderMatrix)(BYTE*, XMFLOAT4X4*);
    static __int64 (*sendPose)(BYTE*);
    static __int64 (*boneMatrices)(BYTE*, BYTE*, BYTE*, int, BYTE*);
    static BYTE* (*viewFamily)(BYTE*, BYTE*);
    static __int64 (*sendEffect)(BYTE*);
    static bool (*copyParticles)(BYTE*, BYTE*);
    static bool (*copyMeshes)(BYTE*, BYTE*);
    static BYTE* (*gpuPacket)(BYTE*, bool);
    static BYTE* (*sceneView)(void*, void*, void*, void*, void*, void*, int);
    static char (*present)(BYTE*, unsigned);

    static constexpr DWORD WorldScene = 0x1A8, WorldTime = 0x5A0, WorldRealTime = 0x5A8;
    static constexpr DWORD PartWorld = 0xB0, PartProxy = 0x440, PartMesh = 0x490, MeshInverseBinds = 776;
    static constexpr DWORD EmitterPart = 0x18, MeshTurnInCopy = 228, GpuTimesInPacket = 0xF8;
    static constexpr DWORD RebuildsWhenMoved = 1760, OwnInverseBinds = 2288, BonesDrawn = 928;

    static constexpr double StepTime = 1.0 / 60.0;

    struct Clock
    {
        double previous, due, moment, pace;

        bool Advance(double now)
        {
            // Frames don't start at even times. The moment each one shows moves at their usual pace and is
            // drawn gently towards the real time, or movement would be uneven too.
            double elapsed = now - previous, before = moment;
            previous = now;
            pace = pace > 0 ? pace + (fmin(elapsed, pace * 2) - pace) * 0.05 : elapsed;
            moment = fmax(before, before + pace + (now - before - pace) * 0.05);
            if (fabs(now - moment) > StepTime) moment = fmax(before, now);

            // A late frame is made up over the next ones, one step at a time. The game reads its input
            // in the step, so two at once would lose presses. A long stop isn't made up at all.
            bool stopped = elapsed <= 0 || elapsed > 0.2;
            if (stopped) *this = { now, 0, now };
            due = stopped ? 1.0 : fmin(12.0, due + (moment - before) / StepTime);
            if (due < 1.0) return false;
            due -= 1.0;
            return true;
        }

        float Fraction() const { return (float)fmin(1.0, due); }
    };

    // Pictures with a step in them take longer to get ready than the ones between, so they would come out in
    // uneven pairs. Each is held until it is as late as the slowest of the recent ones.
    struct Pace
    {
        double late;

        double Moment(double start, double ready)
        {
            late = fmin(fmax(ready - start, late - 0.00005), StepTime);
            return fmax(ready, start + late);
        }
    };

    // Each row is turned and resized in step, which also holds for the mirrored and stretched parts the
    // fighters are made of. Changes nothing when the two are too far apart to have a middle.
    static bool Turn(const XMFLOAT4X4& from, const XMFLOAT4X4& to, float part, float limit, XMFLOAT4X4& out)
    {
        XMFLOAT3 rows[3];
        for (int row = 0; row < 3; ++row)
        {
            XMVECTOR a = XMLoadFloat3((const XMFLOAT3*)from.m[row]);
            XMVECTOR b = XMLoadFloat3((const XMFLOAT3*)to.m[row]);
            float sizeA = XMVectorGetX(XMVector3Length(a)), sizeB = XMVectorGetX(XMVector3Length(b));
            if (sizeA < 0.0001f || sizeB < 0.0001f || XMVectorGetX(XMVector3Dot(a, b)) < limit * sizeA * sizeB) return false;

            XMVECTOR mixed = XMVectorLerp(XMVectorScale(a, 1 / sizeA), XMVectorScale(b, 1 / sizeB), part);
            float size = sizeA + (sizeB - sizeA) * part;
            XMStoreFloat3(&rows[row], XMVectorScale(mixed, size / XMVectorGetX(XMVector3Length(mixed))));
        }
        for (int row = 0; row < 3; ++row) memcpy(out.m[row], &rows[row], sizeof(rows[row]));
        return true;
    }

    static bool SameTurn(const XMFLOAT4X4& a, const XMFLOAT4X4& b)
    {
        return !memcmp(a.m, b.m, 3 * sizeof(a.m[0]));
    }

    static float Apart(const float* a, const float* b)
    {
        return fmaxf(fabsf(a[0] - b[0]), fmaxf(fabsf(a[1] - b[1]), fabsf(a[2] - b[2])));
    }

    // Where a part was at the last two steps.
    struct Track
    {
        XMFLOAT4X4 before, current;
        int step = -1;
        bool moving = false, removed = false;

        void Sample(const XMFLOAT4X4& now, int at)
        {
            if (step < 0) before = now;
            else if (step != at) before = current;
            current = now;
            step = at;
            moving = memcmp(&before, &current, sizeof(now)) != 0;
            if (!moving) return;

            XMFLOAT4X4 test;
            if (Apart(before.m[3], current.m[3]) > Far || (!SameTurn(before, current) && !Turn(before, current, 0.5f, 0.5f, test)))
            {
                before = current;
                moving = false;
            }
        }

        void Settle()
        {
            before = current;
            moving = false;
        }

        void Blend(float part, XMFLOAT4X4& out) const
        {
            if (!moving) return;
            if (!SameTurn(before, current)) Turn(before, current, part, 0.5f, out);
            for (int i = 0; i < 3; ++i) out.m[3][i] = before.m[3][i] + (current.m[3][i] - before.m[3][i]) * part;
        }

        static constexpr float Far = 300;
    };

    struct BoneList
    {
        unsigned short* bones;
        int count, room;
    };

    // A mesh's bones at the last two steps. The renderer's matrix takes a point on the mesh as it was
    // modelled to where the bone puts it now, so the bone's own modelled place shows where it has gone.
    struct Pose
    {
        std::vector<XMFLOAT4X4> before, current;
        std::vector<BYTE> drawnBefore, drawn;
        std::vector<XMFLOAT3> places;
        std::vector<int> moved;
        const BYTE* mesh = nullptr;
        int step = -1;
        bool removed = false;

        // The game only fills in the bones it draws and leaves old memory in the rest.
        void Sample(const XMFLOAT4X4* now, int count, const BYTE* asset, const XMFLOAT4X4* inverseBinds, const BoneList* used, const BoneList* extra, int at)
        {
            if (mesh != asset || (int)current.size() != count)
            {
                mesh = asset;
                places.resize(count);
                for (int i = 0; i < count; ++i)
                {
                    XMStoreFloat3(&places[i], XMMatrixInverse(nullptr, XMLoadFloat4x4(&inverseBinds[i])).r[3]);
                }
                current.assign(now, now + count);
                before = current;
                drawnBefore.assign(count, 0);
            }
            else if (step != at)
            {
                before.swap(current);
                current.assign(now, now + count);
                drawnBefore.swap(drawn);
            }
            else memcpy(current.data(), now, count * sizeof(*now));

            step = at;
            moved.clear();
            drawn.assign(count, 0);
            for (const BoneList* list : { used, extra })
            {
                for (int k = 0; list && k < list->count; ++k)
                {
                    int i = list->bones[k];
                    if (i >= count || drawn[i]) continue;
                    drawn[i] = 1;
                    if (drawnBefore[i] && memcmp(&before[i], &current[i], sizeof(*now)) != 0) moved.push_back(i);
                }
            }
            LeaveOutJumps();
        }

        // Parts put somewhere else go straight there, with all their bones. An arrow whose tip jumps too
        // far and whose feathers don't would be stretched between the two places.
        void LeaveOutJumps()
        {
            std::vector<XMFLOAT3> ways(moved.size());
            std::vector<float> lengths(moved.size());
            bool any = false;
            for (size_t k = 0; k < moved.size(); ++k)
            {
                int i = moved[k];
                XMVECTOR place = XMLoadFloat3(&places[i]);
                XMVECTOR way = XMVectorSubtract(XMVector3Transform(place, XMLoadFloat4x4(&current[i])), XMVector3Transform(place, XMLoadFloat4x4(&before[i])));
                XMStoreFloat3(&ways[k], way);
                lengths[k] = XMVectorGetX(XMVector3Length(way));
                any |= lengths[k] > Reach;
            }
            if (!any) return;

            size_t kept = 0;
            for (size_t k = 0; k < moved.size(); ++k)
            {
                bool jumped = false;
                for (size_t other = 0; other < moved.size() && lengths[k] > Reach / 2; ++other)
                {
                    jumped |= lengths[other] > Reach && Apart(&ways[k].x, &ways[other].x) < Reach / 2;
                }
                if (!jumped) moved[kept++] = moved[k];
            }
            moved.resize(kept);
        }

        // Whips and long hair can turn and change size a lot in one step. Halfway between the two they come
        // out kinked or inside out, with loose pieces beside them. Parts that only turn or only grow come out
        // near the middle and are left to blend.
        bool Torn() const
        {
            for (int i : moved)
            {
                if (SameTurn(before[i], current[i])) continue;
                XMFLOAT4X4 halfway = current[i];
                Turn(before[i], current[i], 0.5f, 0, halfway);
                for (int row = 0; row < 3; ++row)
                {
                    XMVECTOR middle = XMVectorLerp(XMLoadFloat3((const XMFLOAT3*)before[i].m[row]), XMLoadFloat3((const XMFLOAT3*)current[i].m[row]), 0.5f);
                    XMVECTOR off = XMVectorSubtract(XMLoadFloat3((const XMFLOAT3*)halfway.m[row]), middle);
                    if (XMVectorGetX(XMVector3Length(off)) > Kink) return true;
                }
            }
            return false;
        }

        void Settle()
        {
            before = current;
            moved.clear();
        }

        void Blend(float part, XMFLOAT4X4* out) const
        {
            for (int i : moved)
            {
                XMVECTOR place = XMLoadFloat3(&places[i]);
                XMVECTOR from = XMVector3Transform(place, XMLoadFloat4x4(&before[i]));
                XMVECTOR to = XMVector3Transform(place, XMLoadFloat4x4(&current[i]));

                // A hand that flips over keeps its new turn but still follows the arm.
                if (!SameTurn(before[i], current[i])) Turn(before[i], current[i], part, 0, out[i]);
                XMVECTOR at = XMVectorLerp(from, to, part);
                XMVECTOR turned = XMVector3TransformNormal(place, XMLoadFloat4x4(&out[i]));
                XMStoreFloat3((XMFLOAT3*)out[i].m[3], XMVectorSubtract(at, turned));
            }
        }

        static constexpr float Reach = 300;
        static constexpr float Kink = 2.8f;
    };

    // The particles of one emitter at the last two steps. A dead particle's slot goes to a new one, so a
    // slot is only blended while its particle has the same lifetime and is about one step older.
    struct Cloud
    {
        BYTE* emitter;
        std::vector<BYTE> before, current;
        int stride = 0, step = -1;
        float gpuStep = 0;

        enum { LastPlace = 0, Age = 3, Place = 4, LifeRate = 7, Roll = 11, Size = 20, Colour = 24, Floats = 28 };

        void Sample(const BYTE* data, int size, int width, int at)
        {
            if (step != at) before.swap(current);
            if (stride != width) before.clear();
            current.assign(data, data + size);
            stride = width;
            step = at;
        }

        const float* Before(const float* now, size_t offset) const
        {
            if (offset + stride > before.size()) return nullptr;
            const float* then = (const float*)(before.data() + offset);
            float older = now[Age] - then[Age];
            bool same = now[LifeRate] > 0 && now[LifeRate] == then[LifeRate] && older >= 0 && older < 0.05f * now[LifeRate] &&
                Apart(then + Place, now + Place) < Track::Far;
            return same ? then : nullptr;
        }

        static void Mix(const float* then, float* now, int first, int count, float part)
        {
            for (int i = first; i < first + count; ++i) now[i] = then[i] + (now[i] - then[i]) * part;
        }

        // Returns whether anything moved.
        bool Blend(BYTE* data, const unsigned short* slots, int count, int parameters, int turn, float part) const
        {
            bool moving = false;
            for (int i = 0; i < count; ++i)
            {
                size_t offset = (size_t)slots[i] * stride;
                if (offset + stride > current.size()) continue;
                float* now = (float*)(data + offset);
                const float* then = Before((const float*)(current.data() + offset), offset);
                if (!then || !memcmp(then, current.data() + offset, stride)) continue;

                moving = true;
                if (turn)
                {
                    Mix(then, now, turn / 4, 3, part);
                    continue;
                }
                Mix(then, now, LastPlace, LifeRate, part);
                now[Roll] = then[Roll] + remainderf(now[Roll] - then[Roll], XM_2PI) * part;
                Mix(then, now, Size, Floats - Size, part);
                if (parameters) Mix(then, now, parameters / 4, 4, part);
            }
            return moving;
        }
    };

    // An effect is a component with one or more emitters.
    struct Effect
    {
        std::vector<Cloud> clouds;
        int step = -1;
        bool moving = false, removed = false;

        Cloud& Of(BYTE* emitter)
        {
            for (Cloud& cloud : clouds)
            {
                if (cloud.emitter == emitter) return cloud;
            }
            clouds.push_back({ emitter });
            return clouds.back();
        }

        void Settle()
        {
            for (Cloud& cloud : clouds)
            {
                cloud.before.clear();
                cloud.gpuStep = 0;
            }
            moving = false;
        }
    };

    struct View
    {
        float place[3], turn[3], angle;
    };

    static std::atomic<int> request{ -1 };
    static std::atomic<int> vsync{ -1 };
    static std::atomic<bool> active{ false };
    static bool installed;
    static double* frameTime;
    static BYTE* world;
    static BYTE* scene;
    static Clock clock;
    static Pace pace;
    static std::atomic<double> moments[8];
    static std::atomic<unsigned> begun{ 0 };
    static unsigned shown;
    static std::atomic<float> part{ 1.0f };
    static int step;
    static bool stepping;
    static bool stepped, unsent;
    static DWORD gameThread;

    static SRWLOCK lock = SRWLOCK_INIT;
    static std::unordered_map<BYTE*, Track> tracks;
    static std::unordered_map<BYTE*, Pose> poses;
    static std::unordered_map<BYTE*, Effect> effects;

    static View viewBefore, viewNow;
    static void* viewPlayer;
    static int viewStep;
    static std::atomic<int> cutStep; // poses are sent from several threads

    // For the log.
    static double started;
    static int pictures, cuts;
    static std::atomic<int> torn;
    static float timeBefore[2], timeNow[2], shownTime;

    // Help lines and other text the game draws itself are listed in the step and thrown away once drawn.
    // The list is put back for the frames without a step, or the text would blink.
    struct TextList
    {
        BYTE* start;
        BYTE** end;
        void** first;
        CRITICAL_SECTION* guard;
        std::vector<BYTE> kept;
        void* keptFirst;

        static constexpr size_t Largest = 0x17A000;

        bool Find()
        {
            if (!Found(DrawnText)) return false;
            start = AddressIn(DrawnText, 10, Largest);
            first = (void**)AddressIn(DrawnText, 17, sizeof(void*));
            guard = (CRITICAL_SECTION*)AddressIn(DrawnText, 24, sizeof(CRITICAL_SECTION));
            end = (BYTE**)AddressIn(DrawnText, 31, sizeof(void*));
            return start && first && guard && end;
        }

        void Keep()
        {
            if (!start) return;
            EnterCriticalSection(guard);
            size_t size = *end - start;
            keptFirst = size <= Largest ? *first : nullptr;
            if (keptFirst) kept.assign(start, *end);
            LeaveCriticalSection(guard);
        }

        void PutBack()
        {
            if (!start || !keptFirst) return;
            EnterCriticalSection(guard);
            if (!*first && *end == start)
            {
                memcpy(start, kept.data(), kept.size());
                *end = start + kept.size();
                *first = keptFirst;
            }
            LeaveCriticalSection(guard);
        }
    };
    static TextList text;

    // What the renderer is being given on this thread.
    struct Sending
    {
        BYTE* component;
        Track* track;
        Pose* pose;
        Effect* effect;
        bool again;
    };
    static thread_local Sending sending;

    template <typename Kind>
    static Kind* Find(std::unordered_map<BYTE*, Kind>& all, BYTE* component, bool add)
    {
        Kind* found = nullptr;
        AcquireSRWLockExclusive(&lock);
        if (add) found = &all[component];
        else
        {
            auto at = all.find(component);
            if (at != all.end()) found = &at->second;
        }
        ReleaseSRWLockExclusive(&lock);
        return found;
    }

    static XMFLOAT4X4* RenderMatrixHook(BYTE* component, XMFLOAT4X4* out)
    {
        XMFLOAT4X4* result = renderMatrix(component, out);
        if (sending.component == component && sending.track)
        {
            if (!sending.again) sending.track->Sample(*result, step);
            sending.track->Blend(part, *result);
        }
        return result;
    }

    static void SendTransform(void (*send)(BYTE*, BYTE*), BYTE* to, BYTE* component)
    {
        if (!active || to != scene || (sending.component == component && sending.track))
        {
            send(to, component);
            return;
        }

        Track* track = Find(tracks, component, true);
        track->removed = false;
        Sending outer = sending;
        sending = { component, track };
        send(to, component);
        sending = outer;
        // Parts the engine rebuilds each time they move would be rebuilt on every frame.
        if (*(BYTE**)(component + PartProxy) == nullptr ||
            (*(bool (***)(BYTE*))component)[RebuildsWhenMoved / sizeof(void*)](component)) track->removed = true;
    }

    static void UpdateTransformHook(BYTE* to, BYTE* component)
    {
        SendTransform(updateTransform, to, component);
    }

    static void AddPartHook(BYTE* to, BYTE* component)
    {
        if (active && to == scene)
        {
            Pose* pose = Find(poses, component, false);
            if (pose) pose->removed = false;
        }
        SendTransform(addPart, to, component);
    }

    static void RemovePartHook(BYTE* from, BYTE* component)
    {
        if (active && from == scene)
        {
            Track* track = Find(tracks, component, false);
            Pose* pose = Find(poses, component, false);
            Effect* effect = Find(effects, component, false);
            if (track) track->removed = true;
            if (pose) pose->removed = true;
            if (effect) effect->removed = true;
        }
        removePart(from, component);
    }

    static __int64 SendPoseHook(BYTE* component)
    {
        if (!active || *(BYTE**)(component + PartWorld) != world) return sendPose(component);

        Sending outer = sending;
        sending = { component, nullptr, Find(poses, component, true) };
        sending.pose->removed = false;
        __int64 result = sendPose(component);
        sending = outer;
        return result;
    }

    static __int64 BoneMatricesHook(BYTE* out, BYTE* component, BYTE* data, int detail, BYTE* extra)
    {
        __int64 result = boneMatrices(out, component, data, detail, extra);
        if (sending.component != component || !sending.pose) return result;

        XMFLOAT4X4* bones = *(XMFLOAT4X4**)out;
        int count = *(int*)(out + 8);
        Pose& pose = *sending.pose;
        if (!sending.again)
        {
            BYTE* mesh = *(BYTE**)(component + PartMesh);
            BYTE* binds = mesh ? mesh + MeshInverseBinds : nullptr;
            BYTE* own = (*(BYTE* (***)(BYTE*))component)[OwnInverseBinds / sizeof(void*)](component);
            if (own && binds && *(int*)(own + 8) == *(int*)(binds + 8)) binds = own;
            if (!bones || !binds || count <= 0 || count > 4096 || count != *(int*)(binds + 8)) return result;
            if (detail < 0 || detail >= *(int*)(data + 8)) return result;
            const BoneList* used = (BoneList*)((*(BYTE***)data)[detail] + BonesDrawn);
            pose.Sample(bones, count, mesh, *(XMFLOAT4X4**)binds, used, (BoneList*)extra, step);
            if (pose.Torn())
            {
                // The whole picture waits for this step, or the camera would be behind the fighter.
                if (cutStep.exchange(step) != step) ++torn;
                part = 1;
            }
        }
        if (bones && count == (int)pose.current.size()) pose.Blend(part, bones);
        return result;
    }

    static __int64 SendEffectHook(BYTE* component)
    {
        if (!active || *(BYTE**)(component + PartWorld) != world || !*(BYTE**)(component + PartProxy)) return sendEffect(component);

        Sending outer = sending;
        Effect* effect = Find(effects, component, true);
        sending = { component, nullptr, nullptr, effect };
        effect->removed = effect->moving = false;
        effect->step = step;
        __int64 result = sendEffect(component);
        sending = outer;
        return result;
    }

    // The renderer's copy of an emitter: how many particles, their size, the particles and which are alive.
    struct ParticleCopy
    {
        BYTE table[12];
        int count, stride, gap[2], bytes, slots;
        BYTE* data;
        unsigned short* alive;
        BYTE more[92];
        int parameters;

        bool Valid() const
        {
            return data && alive && count > 0 && count <= slots && stride >= Cloud::Floats * 4 && stride % 16 == 0 &&
                stride <= 4096 && slots <= 65535 && bytes == stride * slots && parameters >= 0 && parameters <= stride - 16;
        }
    };

    static bool CopyParticlesHook(BYTE* emitter, BYTE* out)
    {
        if (PostProcessing::DarkensCorners(*(BYTE**)(emitter + EmitterPart))) return false;

        bool filled = copyParticles(emitter, out);
        Effect* effect = sending.effect;
        const ParticleCopy& copy = *(ParticleCopy*)out;
        if (!filled || !effect || *(BYTE**)(emitter + EmitterPart) != sending.component || !copy.Valid()) return filled;

        Cloud& cloud = effect->Of(emitter);
        if (!sending.again) cloud.Sample(copy.data, copy.stride * copy.slots, copy.stride, step);
        if (cloud.stride == copy.stride) effect->moving |= cloud.Blend(copy.data, copy.alive, copy.count, copy.parameters, 0, part);
        return filled;
    }

    static bool CopyMeshesHook(BYTE* emitter, BYTE* out)
    {
        bool filled = copyMeshes(emitter, out);
        Effect* effect = sending.effect;
        const ParticleCopy& copy = *(ParticleCopy*)out;
        if (!filled || !effect || *(BYTE**)(emitter + EmitterPart) != sending.component || !copy.Valid()) return filled;

        int turn = *(int*)(out + MeshTurnInCopy);
        Cloud& cloud = effect->Of(emitter);
        if (turn >= Cloud::Floats * 4 && turn <= copy.stride - 36 && cloud.stride == copy.stride)
        {
            cloud.Blend(copy.data, copy.alive, copy.count, 0, turn + 24, part);
        }
        return filled;
    }

    // Sparks and dust simulated on the graphics card can't be blended here. The engine has a second pass
    // that moves a copy only for the picture, so that copy is wound back to the moment being shown.
    struct GpuTimes
    {
        float length;
        int times;
        float shownLength;
        int shownTimes;
        float elapsed;
    };

    static BYTE* GpuPacketHook(BYTE* emitter, bool selected)
    {
        BYTE* packet = gpuPacket(emitter, selected);
        Effect* effect = sending.effect;
        if (!packet || !effect || *(BYTE**)(emitter + EmitterPart) != sending.component) return packet;

        GpuTimes& times = *(GpuTimes*)(packet + GpuTimesInPacket);
        float& step = effect->Of(emitter).gpuStep;
        bool usual = times.times == 1 && times.shownTimes == 0 && times.length == times.elapsed;
        if (!sending.again) step = usual && times.elapsed > 0 && times.elapsed < 0.05f ? times.elapsed : 0;
        else if (!usual || times.elapsed != 0) step = 0;
        if (step <= 0) return packet;

        times.shownLength = -step * (1 - part);
        times.shownTimes = 1;
        effect->moving = true;
        return packet;
    }

    static void Send(BYTE* component, Effect& effect)
    {
        if (!*(BYTE**)(component + PartProxy)) return;
        sending = { component, nullptr, nullptr, &effect, true };
        sendEffect(component);
        sending = {};
    }

    static void Send(BYTE* component, Track& track)
    {
        sending = { component, &track, nullptr, nullptr, true };
        updateTransform(scene, component);
        sending = {};
    }

    static void Send(BYTE* component, Pose& pose)
    {
        sending = { component, nullptr, &pose, nullptr, true };
        sendPose(component);
        sending = {};
    }

    template <typename Kind>
    static void DropRemoved(std::unordered_map<BYTE*, Kind>& all)
    {
        for (auto at = all.begin(); at != all.end();) at = at->second.removed ? all.erase(at) : std::next(at);
    }

    static bool Moving(const Track& track) { return track.moving; }
    static bool Moving(const Pose& pose) { return !pose.moved.empty(); }
    static bool Moving(const Effect& effect) { return effect.moving; }

    // Whatever stopped in this step is still drawn just short of where it stopped.
    template <typename Kind>
    static void SendStopped(std::unordered_map<BYTE*, Kind>& all, int now)
    {
        for (auto& entry : all)
        {
            if (entry.second.step == now || !Moving(entry.second)) continue;
            entry.second.Settle();
            Send(entry.first, entry.second);
        }
    }

    template <typename Kind>
    static void SendMoving(std::unordered_map<BYTE*, Kind>& all)
    {
        for (auto& entry : all)
        {
            if (Moving(entry.second)) Send(entry.first, entry.second);
        }
    }

    static double Seconds()
    {
        static LARGE_INTEGER frequency;
        if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return (double)now.QuadPart / frequency.QuadPart;
    }

    static void ReadTime()
    {
        memcpy(timeBefore, timeNow, sizeof(timeNow));
        timeNow[0] = *(float*)(world + WorldTime);
        timeNow[1] = *(float*)(world + WorldRealTime);
    }

    static void WorldTickHook(BYTE* ticked, int kind, float elapsed)
    {
        if (!active || ticked != world)
        {
            worldTick(ticked, kind, elapsed);
            return;
        }

        ++pictures;
        bool due = clock.Advance(Seconds());
        moments[begun % 8] = clock.moment;
        ++begun;
        if (due) ++step;
        part = step == cutStep ? 1 : clock.Fraction();
        if (due)
        {
            // Some code asks the engine for the length of the frame instead of using what it is given.
            double frame = *frameTime;
            *frameTime = StepTime;
            stepping = true;
            worldTick(ticked, kind, (float)StepTime);
            stepping = false;
            *frameTime = frame;
            ReadTime();
            text.Keep();
        }
        else text.PutBack();
        stepped = due;
        unsent = true;
    }

    // The engine sends the renderer everything that changed in the step just before it draws. What it
    // leaves out, because it stopped or because there was no step, is sent here.
    static void SendChangesHook(BYTE* from)
    {
        sendChanges(from);
        if (!active || from != world || stepping || !unsent) return;

        unsent = false;
        DropRemoved(tracks);
        DropRemoved(poses);
        DropRemoved(effects);
        if (stepped)
        {
            SendStopped(tracks, step);
            SendStopped(poses, step);
            SendStopped(effects, step);
        }
        if (!stepped || step == cutStep)
        {
            SendMoving(tracks);
            SendMoving(poses);
            SendMoving(effects);
        }
    }

    static float Between(float from, float to) { return from + (to - from) * part; }

    static float TurnBetween(float from, float to)
    {
        return from + remainderf(to - from, 360.0f) * part;
    }

    // The camera's place, direction and angle, before the fix widens it.
    static void BlendView(void* player, BYTE* view)
    {
        if (!active || stepping || (viewPlayer && viewPlayer != player)) return;

        View now;
        memcpy(&now, view, sizeof(now));
        if (!viewPlayer)
        {
            viewPlayer = player;
            viewBefore = now;
        }
        else if (viewStep != step) viewBefore = viewNow;
        viewStep = step;
        viewNow = now;

        // Supers move the camera up to about 120 units and 5 degrees in one step. A change of shot goes further or
        // changes the angle by 6.
        bool cut = Apart(viewBefore.place, viewNow.place) > 150 || fabsf(viewBefore.angle - viewNow.angle) > 5;
        for (int i = 0; i < 3; ++i) cut |= fabsf(remainderf(viewNow.turn[i] - viewBefore.turn[i], 360.0f)) > 12;
        if (cut)
        {
            // Nothing else is blended across a change of shot either.
            viewBefore = viewNow;
            if (cutStep != step) ++cuts;
            cutStep = step;
            part = 1;
            return;
        }

        for (int i = 0; i < 3; ++i)
        {
            now.place[i] = Between(viewBefore.place[i], viewNow.place[i]);
            now.turn[i] = TurnBetween(viewBefore.turn[i], viewNow.turn[i]);
        }
        now.angle = Between(viewBefore.angle, viewNow.angle);
        memcpy(view, &now, sizeof(now));
    }

    // Grass, water and other moving materials follow the time the picture is given. Menus and the HUD are
    // drawn on another thread for the same scene and keep their own time.
    static BYTE* ViewFamilyHook(BYTE* family, BYTE* values)
    {
        bool fight = active && !stepping && *(BYTE**)(values + 8) == scene && GetCurrentThreadId() == gameThread;
        if (!fight) return viewFamily(family, values);

        float* times = (float*)(values + 0x44);
        float original[3] = { times[0], times[1], times[2] };
        times[0] = Between(timeBefore[0], timeNow[0]);
        times[1] = fmaxf(0.0f, times[0] - shownTime);
        times[2] = Between(timeBefore[1], timeNow[1]);
        shownTime = times[0];
        BYTE* result = viewFamily(family, values);
        memcpy(times, original, sizeof(original));
        return result;
    }

    // Grass, water, stage lights and the HUD gauges run on clocks of the game's own. The renderer reads
    // them later from the player's controller, so each frame gets its own copy with the blended times.
    struct StageClocks
    {
        BYTE colours[0x40];
        float game, stage, lastStage;
    };
    static StageClocks clockBefore, clockNow;
    static int clockStep, clocksInView;
    static float shownStage;

    static BYTE* SceneViewHook(void* player, void* family, void* place, void* turn, void* viewport, void* drawer, int eye)
    {
        BYTE* view = sceneView(player, family, place, turn, viewport, drawer, eye);
        if (!active || stepping || !view || viewPlayer != player) return view;

        StageClocks*& used = *(StageClocks**)(view + clocksInView);
        if (!used) return view;

        if (clockStep != step)
        {
            clockBefore = clockStep < 0 ? *used : clockNow;
            clockStep = step;
        }
        clockNow = *used;

        static StageClocks copies[8];
        static unsigned next;
        StageClocks& copy = copies[next++ % 8];
        copy = clockNow;
        if (clockNow.game > clockBefore.game) copy.game = Between(clockBefore.game, clockNow.game);
        if (clockNow.stage > clockBefore.stage) copy.stage = Between(clockBefore.stage, clockNow.stage);
        copy.lastStage = fminf(shownStage, copy.stage);
        shownStage = copy.stage;
        used = &copy;
        return view;
    }

    static void WaitUntil(double moment)
    {
        // The last millisecond is waited out by hand, because a timer can be that much late.
        static HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        LARGE_INTEGER wait;
        wait.QuadPart = -(LONGLONG)((moment - Seconds() - 0.001) * 1e7);
        if (timer && wait.QuadPart < 0 && SetWaitableTimer(timer, &wait, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, 20);
        while (Seconds() < moment) YieldProcessor();
    }

    static void HoldPicture()
    {
        unsigned ready = begun;
        if (shown == ready) return;

        // Some pictures are never shown, such as while the window is minimised.
        if (ready - shown > 3) shown = ready - 1;
        double start = moments[shown++ % 8];
        WaitUntil(pace.Moment(start, Seconds()));
    }

    static char PresentHook(BYTE* viewport, unsigned interval)
    {
        int wanted = vsync;
        if (active && wanted == 0) HoldPicture();
        return present(viewport, wanted < 0 ? interval : wanted);
    }

    static void Stop(const char* why, bool here)
    {
        // Leave everything drawn exactly where the fight has it, unless the fight itself is gone.
        if (here)
        {
            DropRemoved(tracks);
            DropRemoved(poses);
            DropRemoved(effects);
            SendStopped(tracks, -1);
            SendStopped(poses, -1);
            SendStopped(effects, -1);
        }
        active = false;
        vsync = -1;
        tracks.clear();
        poses.clear();
        effects.clear();
        text.keptFirst = nullptr;
        world = scene = nullptr;
        part = 1;
        double seconds = fmax(Seconds() - started, 0.001);
        Log("Smooth motion off: %s. The game's own frame rate and VSync are back. In %.1f seconds: %d fight updates (%.2f a second), "
            "%d pictures (%.1f a second), %d changes of camera shot, %d updates shown as they were because a part spun and changed size too much to blend.",
            why, seconds, step, step / seconds, pictures, pictures / seconds, cuts, torn.load());
    }

    static void Start(BYTE* fight, int rate, int sync)
    {
        world = fight;
        scene = *(BYTE**)(fight + WorldScene);
        gameThread = GetCurrentThreadId();
        clock = {};
        step = 0;
        viewPlayer = nullptr;
        viewStep = 0;
        cutStep = -1;
        clockStep = -1;
        timeNow[0] = *(float*)(fight + WorldTime);
        timeNow[1] = *(float*)(fight + WorldRealTime);
        memcpy(timeBefore, timeNow, sizeof(timeNow));
        shownTime = timeNow[0];
        vsync = sync;
        started = Seconds();
        pictures = cuts = 0;
        torn = 0;
        active = true;
        Log("Smooth motion on: 60 steps a second, %d frames (0 = Unlimited), VSync %d.", rate, sync);
    }

    static int RateSetting(const char* text)
    {
        if (!_stricmp(text, "Unlimited")) return 0;
        size_t size = strlen(text);
        if (!size || size > 3 || strspn(text, "0123456789") != size) return -1;
        int value = atoi(text);
        return value > 60 && value <= 500 ? value : -1;
    }

    static constexpr int SyncBit = 1024;

    static void ReadSettings()
    {
        char enabled[16], limit[32], sync[16];
        GetPrivateProfileStringA("Experimental", "VisualInterpolation", "0", enabled, sizeof(enabled), g_iniPath);
        GetPrivateProfileStringA("Experimental", "BattleFPS", "Unlimited", limit, sizeof(limit), g_iniPath);
        GetPrivateProfileStringA("Experimental", "BattleVSync", "0", sync, sizeof(sync), g_iniPath);

        int rate = RateSetting(limit);
        bool usable = rate >= 0 && (!strcmp(sync, "0") || !strcmp(sync, "1"));
        int wanted = !strcmp(enabled, "1") && usable ? rate + (*sync == '1' ? SyncBit : 0) : -1;
        static bool first = true;
        if (!first && wanted == request) return;

        first = false;
        request = wanted;
        Log("VisualInterpolation %s, BattleFPS %s, BattleVSync %s: %s.", enabled, limit, sync, wanted >= 0 ?
            "smooth motion in offline fights" : usable ? "fights keep the game's own timing" : "a value is invalid, fights keep the game's own timing");
    }

    // Called before each frame is timed. Gives the frame limit for a smoothed fight, or -1 to leave the
    // frame to the game.
    static int FrameLimit(BYTE* fight, bool fixedRate)
    {
        int wanted = request;
        bool run = installed && wanted >= 0 && fixedRate && fight && LocalFight(fight);
        bool here = fight && fight == world && *(BYTE**)(fight + WorldScene) == scene;
        if (active && (!run || !here)) Stop(!here ? "the fight was left" : wanted < 0 ? "turned off" : "not an offline fight", here);
        if (!run) return -1;

        int rate = wanted & (SyncBit - 1), sync = wanted >= SyncBit;
        if (!active) Start(fight, rate, sync);
        vsync = sync;
        return rate;
    }

    static bool Install(BYTE* timing, bool modeKnown)
    {
        // The frame's length is stored and later taken away by the same function.
        bool found = timing && ReadableImageRange(timing - g_base, 0x1D0) && !memcmp(timing + 0xE5, "\xF2\x0F\x11\x0D", 4) &&
            !memcmp(timing + 0x1C0, "\xF2\x0F\x5C\x15", 4);
        frameTime = found ? (double*)NativeReference(timing, 0xE9, sizeof(double)) : nullptr;
        found = frameTime && (BYTE*)frameTime == NativeReference(timing, 0x1C4, sizeof(double));

        installed = InstallFeature("Smooth motion in offline fights", { Require("frame length", found), Require("offline fights told apart", modeKnown),
            Detour(RenderMatrix, &RenderMatrixHook, &renderMatrix), Detour(UpdateTransform, &UpdateTransformHook, &updateTransform),
            Detour(AddPart, &AddPartHook, &addPart), Detour(RemovePart, &RemovePartHook, &removePart),
            Detour(BoneMatrices, &BoneMatricesHook, &boneMatrices), Detour(SendPose, &SendPoseHook, &sendPose),
            Detour(SendChanges, &SendChangesHook, &sendChanges), Detour(ViewFamily, &ViewFamilyHook, &viewFamily), Detour(Present, &PresentHook, &present),
            Detour(WorldTick, &WorldTickHook, &worldTick) });
        InstallFeature("Smooth particles in offline fights", { Require("smooth motion", installed),
            Require("mesh particles use the same copy", CallsTarget(CopyMeshes, 22, CopyParticles)),
            Detour(CopyParticles, &CopyParticlesHook, &copyParticles), Detour(CopyMeshes, &CopyMeshesHook, &copyMeshes),
            Detour(SendEffect, &SendEffectHook, &sendEffect) });
        InstallFeature("Smooth GPU particles in offline fights", { Require("smooth particles", sendEffect != nullptr),
            Require("times in the packet", Found(GpuPacket) && Found(GpuTiming) && Found(GpuElapsed) && GpuTiming.at > GpuPacket.at &&
                GpuElapsed.at > GpuTiming.at && GpuElapsed.at < GpuPacket.at + 0x1000),
            Detour(GpuPacket, &GpuPacketHook, &gpuPacket) });
        clocksInView = Found(StageClock) ? *(int*)(StageClock.at + 16) : 0;
        InstallFeature("Smooth stage scenery in offline fights", { Require("smooth motion", installed),
            Require("clock's place in the view", clocksInView >= 0x1000 && clocksInView < 0x4000), Require("clock layout", Found(StageClockUsed)),
            Detour(SceneView, &SceneViewHook, &sceneView) });
        if (!text.Find())
        {
            text.start = nullptr;
            Log("Smooth motion: the game's own text list wasn't found, so its help lines can blink above 60 FPS.");
        }
        return installed;
    }
}
