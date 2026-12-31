#pragma once
#include <atomic>
#include <unordered_map>
#include <vector>
#include "Motion.h"

// A fight runs the battle, its effects and the engine in one update, 60 times a second, and each
// update moves on by exactly 1/60 of a second however fast it is called. So the updates are left
// alone, and extra frames are drawn between them. An extra frame shows everything part of the way
// from the last update to the current one, which puts the picture up to one update behind.
//
// The game's own positions are never changed. The engine copies them to its drawing side through a
// few functions, and those are handed a blended copy instead.
namespace Interpolation
{
    // Waits for the next frame and works out how long the last one took.
    static Target Pace = { "frame pacing", "40 55 57 48 8D 6C 24 B1 48 81 EC C8 00 00 00 48 8B F9 48 8B 89 D0 07 00 00 48 85 C9 74 ? 48 8B 01 48 8B D7 FF 90 70 02 00 00 84 C0" };
    static Target Limit = { "frame rate limit", "48 83 EC 58 48 63 81 40 0C 00 00 45 33 D2 0F 29 74 24 40 0F 57 F6 48 89 74 24 68 41 0F B6 F0" };
    static Target FrameTime = { "frame time", "F2 0F 5D 05 ? ? ? ? F2 0F 11 05 ? ? ? ?" };
    static Target Update = { "engine update", "44 88 44 24 18 55 41 54 41 55 48 8D 6C 24 B9 48 81 EC D0 00 00 00 4C 8B E1 0F 29 B4 24 A0 00 00 00" };
    // The end of that update, where it draws. Extra frames do the same two calls.
    static Target Drawing = { "engine drawing", "45 84 ED 75 ? 44 38 2D ? ? ? ? 75 ? E8 ? ? ? ? 84 C0 74 ? 49 8B 04 24 B2 01 49 8B CC FF 90 58 04 00 00 48 8B 05 ? ? ? ? "
        "48 85 C0 75 ? 44 8B C7 48 8D 15 ? ? ? ? 48 8D 4D CF E8 ? ? ? ? 48 8B 18 E8 ? ? ? ? 48 8B C8 48 8B D3 E8 ? ? ? ? 48 89 05 ? ? ? ? 48 8B 10 48 8B C8 FF 92 20 01 00 00" };
    // The engine counts its frames here, and some parts only work on every second or third one.
    static Target FrameNumber = { "frame number", "48 8B 05 ? ? ? ? 48 FF C0 48 89 05 ? ? ? ? 48 83 F8 06 76 ?" };
    static Target Redraw = { "viewport drawing", "48 89 5C 24 08 57 48 83 EC 20 48 8B D9 0F B6 FA 48 8D 0D ? ? ? ? E8 ? ? ? ? 48 8B 8B 88 07 00 00 48 85 C9 74 ?" };
    static Target WorldClock = { "world clock", "F3 0F 10 83 20 05 00 00 8B 85 B4 00 00 00 F3 0F 11 85 A4 00 00 00 83 C8 10 F3 0F 10 8B 30 05 00 00 F3 0F 11 8D A8 00 00 00 F3 0F 10 83 28 05 00 00 F3 0F 11 85 AC 00 00 00 EB ? 8B 85 B4 00 00 00 83 C8 02 48 8D 95 80 00 00 00" };
    // Sends every part that changed to the drawing side.
    static Target SendAll = { "changed parts", "40 55 56 48 8D 6C 24 C8 48 81 EC 38 01 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 10 48 8B F1 48 8D 0D ? ? ? ? E8 ? ? ? ? 48 8D 0D ? ? ? ? E8 ? ? ? ? "
        "83 BE 18 02 00 00 00 7F ? 83 BE 08 02 00 00 00 7F ? F6 86 1F 01 00 00 01" };
    static Target SendPart = { "one changed part", "40 53 48 83 EC 20 0F B6 81 88 00 00 00 48 8B D9 A8 01 74 ? A8 20 74 ? A8 02 74 ? 48 8B 01 FF 90 E8 02 00 00 0F B6 83 88 00 00 00 A8 01 74 ? 48 8B 83 B0 00 00 00 48 83 B8 B0 01 00 00 00 74 ? "
        "48 8B 03 33 D2 48 8B CB 48 83 C4 20 5B 48 FF A0 D0 02 00 00 A8 40 74 ? 48 8B 01 FF 90 D8 02 00 00 0F B6 83 88 00 00 00 84 C0 79 ? 48 8B 03 48 8B CB 48 83 C4 20 5B 48 FF A0 E0 02 00 00" };
    static Target DrawMatrix = { "drawn position", "48 83 EC 18 0F 10 89 D0 01 00 00 48 8B C2 0F 28 D9 0F 29 34 24 0F 58 D9 0F 28 E1 0F 28 C1" };
    static Target MovePart = { "moved part", "40 55 53 57 48 8D AC 24 60 FC FF FF 48 81 EC A0 04 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 E0 02 00 00 48 8B 01 48 8B DA 48 8B F9 FF 90 40 02 00 00 F3 0F 10 9B 88 02 00 00 F3 0F 10 90 20 05 00 00" };
    static Target Bones = { "bone positions", "48 8B B2 30 04 00 00 48 8B F9 48 8D 8A 38 04 00 00 45 8B E9 48 8B DA E8 ? ? ? ? 48 8D 8E 88 01 00 00 48 89 8C 24 90 00 00 00 4C 8D A3 B0 04 00 00 48 85 C0 74 ? 44 8B 96 B0 01 00 00 45 39 54 24 08 75 ? "
        "48 63 88 94 04 00 00 4C 8D B0 50 04 00 00" };
    // Flashes, fades and other flat drawing are queued by the update and thrown away once drawn.
    static Target DrawQueue = { "flat drawing", "48 8D 05 ? ? ? ? 4C 89 2D ? ? ? ? 48 8D 0D ? ? ? ? 48 89 05 ? ? ? ?" };
    static Target Present = { "D3D11 viewport", "48 89 5C 24 10 55 56 57 48 83 EC 40 33 FF 0F B6 EA 33 C0 48 8B D9 40 B6 01 F0 0F B1 79 5C 74 ? 48 8B 49 70 48 85 C9" };
    // Menus and the HUD run here, once for every frame drawn.
    static Target Menus = { "menu and HUD updates", "48 89 5C 24 10 57 48 83 EC 40 48 8B 81 E0 03 00 00 48 8B FA 0F 29 74 24 30 0F 28 F3 48 8B D9 48 85 C0" };
    // Unreal's base classes have a getter of their own shape.
    static const char BaseClassGetter[] =
        "4C 8B DC 48 81 EC 88 00 00 00 48 8B 05 ? ? ? ? 48 85 C0 0F 85 ? ? ? ? 49 89 43 F0 4C 8D 0D ? ? ? ? 88 44 24 70 "
        "4C 8D 05 ? ? ? ? 48 8D 05 ? ? ? ? 49 89 43 E0 48 8D 15 ? ? ? ?";
    static Target PrimitiveClass = { "drawn part", BaseClassGetter, false, nullptr, 0, L"PrimitiveComponent", 0x3E };
    static Target SkinnedClass = { "character part", BaseClassGetter, false, nullptr, 0, L"SkinnedMeshComponent", 0x3E };

    static constexpr DWORD FixedRateFlag = 0x7B8, FixedRate = 0x7BC, DrawSlot = 0x458, AfterDrawSlot = 0x120;
    static constexpr DWORD WorldScene = 0x1B0, WorldTime = 0x520;
    static constexpr DWORD ChangedParts[] = { 0x200, 0x210 };
    static constexpr DWORD PartState = 0x88, PartOwner = 0xA8, PartPlace = 0x1D0, PartProxy = 0x3E8, SendPoseSlot = 0x2E0, RemakesSlot = 0x6C0;
    static constexpr BYTE Registered = 0x01, Remade = 0x20, Moved = 0x40, Posed = 0x80;
    static constexpr DWORD MeshBones = 0x1A8, MeshBoneSize = 12, MeshBoneParent = 8;
    static constexpr DWORD PartMesh = 0x430, PartLeader = 0x438, PartBones = 0x450, PartBoneSet = 0x494, PartPoseNumber = 0x498;
    static constexpr DWORD ViewportWindow = 0x40;
    static constexpr DWORD BattleSimulation = 0xC38;

    // Anything that jumps further than this in one update was put there, not moved there.
    static constexpr float MoveLimit = 120.0f, PoseLimit = 80.0f, ViewLimit = 150.0f, ViewTurnLimit = 10.0f;

    enum Layer { CameraLayer = 1, MoveLayer = 2, PoseLayer = 4, EffectLayer = 8, CardLayer = 16, MenuLayer = 32, AllLayers = 63 };

    static void (*pace)(BYTE*);
    static float (*limit)(BYTE*, float, bool);
    static void (*update)(BYTE*, float, bool);
    static void (*redraw)(BYTE*, bool);
    static void (*sendAll)(BYTE*);
    static float* (*drawMatrix)(BYTE*, float*);
    static bool (*present)(BYTE*, bool);
    static void (*menus)(BYTE*, BYTE*, double, float);

    static double* frameTime;
    static ULONGLONG* frameNumber;
    static BYTE* drawingOff;
    static BYTE* renderer;
    static BYTE* queueStart;
    static BYTE* queueHead;
    static BYTE* queueLock;
    static BYTE* queueNext;

    // -1 is off. Otherwise the frame limit, plus 1024 for VSync.
    static std::atomic<int> request{ -1 };
    static std::atomic<int> vsync{ -1 };
    static std::atomic<int> layers{ AllLayers };

    static bool active, pacing, paced, updateDue, updating, showing;
    static DWORD thread;
    static BYTE* world;
    static Motion::Clock timer;
    static Motion::Lead lead;
    static LARGE_INTEGER lastFrame, frequency;
    static double elapsed;
    static float blend;
    static unsigned step;
    static float worldBefore[2];

    // Extra frames move the engine's frame number on as well, so updates get a count of their own.
    // It carries on until the stage is gone, since nothing in it should see the number jump.
    static ULONGLONG realNumber, ownNumber;
    static BYTE* numbered;
    static bool counting;

    static Motion::View viewFrom, viewTo;
    static unsigned viewStep, cutStep;
    static bool viewMoves;

#include "Particles.h"

    struct Track
    {
        int index;
        BYTE* type;
        bool drawn, character, effect, listed, visible;
        unsigned moved, posed;
        // What the drawing side has: the update's own value, or one of the blends.
        bool placeSettled, poseSettled;
        bool moves, poses;
        Motion::Transform from, to;
        BYTE* mesh;
        int leader;
        // Too different from the last pose to blend.
        bool apart;
        BYTE* owner;
        Track* body;
        unsigned mixed;
        std::vector<int> parents, holders;
        std::vector<Motion::Transform> poseFrom, poseTo, poseNow;
        std::vector<Particles::Cloud> clouds;
    };
    struct Change { BYTE* part; BYTE state; };
    struct BoneList { Motion::Transform* at; int count, capacity; };
    // Something of the game's that points at a blended copy until everything is sent.
    struct Swap { void** at; void* own; };

    static std::unordered_map<BYTE*, Track> tracks;
    static std::vector<BYTE*> listed;
    static std::vector<Change> changes;
    static std::vector<Swap> swaps;
    static std::vector<BYTE*> resends;
    static std::unordered_map<BYTE*, Track*> bodies;
    static std::vector<BYTE> kept;
    static BYTE* keptHead;

    static bool unmatched;
    static unsigned frame;

    // The part being sent, and the place it is sent with.
    static BYTE* sending;
    static Motion::Transform sendingPlace;

    struct Totals
    {
        unsigned steps, frames, moved, posed, jumps, poseJumps, cuts, menusHeld;
        float furthest, furthestPose;
        double seconds;
    };
    static Totals totals;

    static void ReadSettings()
    {
        char enabled[16], rate[32], sync[16];
        GetPrivateProfileStringA("Experimental", "VisualInterpolation", "0", enabled, sizeof(enabled), g_iniPath);
        GetPrivateProfileStringA("Experimental", "BattleFPS", "Unlimited", rate, sizeof(rate), g_iniPath);
        GetPrivateProfileStringA("Experimental", "BattleVSync", "0", sync, sizeof(sync), g_iniPath);
        int frames = Motion::Rate(rate);
        bool on = strcmp(enabled, "1") == 0 && frames >= 0 && (strcmp(sync, "0") == 0 || strcmp(sync, "1") == 0);
        int wanted = on ? frames + (*sync == '1' ? 1024 : 0) : -1;
        layers = GetPrivateProfileIntA("Internal", "InterpolationLayers", AllLayers, g_iniPath);
        static char last[80];
        char now[80];
        sprintf_s(now, "%s/%s/%s/%d", enabled, rate, sync, layers.load());
        if (strcmp(now, last) == 0) return;
        strcpy_s(last, now);
        request = wanted;
        Log("Experimental VisualInterpolation=%s BattleFPS=%s BattleVSync=%s: %s", enabled, rate, sync,
            wanted >= 0 ? "extra frames in offline fights" : strcmp(enabled, "1") == 0 ? "a value is not valid, left off" : "off");
        if (layers != AllLayers) Log("Only these interpolation layers are on: %d", layers.load());
    }

    static BYTE* ObjectEntry(int index)
    {
        BYTE** chunks = *(BYTE***)ObjectTable;
        int chunk = index >> 16;
        if (!chunks || index < 0 || index >= *(int*)(ObjectTable + ObjectCount) || chunk >= *(int*)(ObjectTable + ChunkCount) || !chunks[chunk]) return nullptr;
        return chunks[chunk] + (index & 0xFFFF) * ObjectEntrySize;
    }

    static bool Alive(BYTE* part, const Track& track)
    {
        BYTE* entry = ObjectEntry(track.index);
        const DWORD unreachableOrPendingKill = 0x60000000;
        return entry && *(BYTE**)entry == part && !(*(DWORD*)(entry + ObjectEntryFlags) & unreachableOrPendingKill) &&
            *(BYTE**)(part + ObjectClass) == track.type && (part[PartState] & Registered);
    }

    static void SendPlace(BYTE* part, const Motion::Transform* place)
    {
        if (place)
        {
            sendingPlace = *place;
            sending = part;
        }
        ((void (*)(BYTE*, BYTE*))(MovePart.at))(*(BYTE**)(world + WorldScene), part);
        sending = nullptr;
    }

    // Sends a part's pose, or an effect's particles.
    static void SendPose(BYTE* part, bool character)
    {
        // The drawing side keeps the pose before this one to work out motion, and tells them apart
        // by this number.
        if (character) ++*(unsigned*)(part + PartPoseNumber);
        (*(void (**)(BYTE*))(*(BYTE**)part + SendPoseSlot))(part);
    }

    static bool SamePlace(const Motion::Transform& a, const Motion::Transform& b)
    {
        return memcmp(&a, &b, sizeof(a)) == 0;
    }

    static void RecordPlace(BYTE* part, Track& track, bool fresh, bool visible)
    {
        Motion::Transform now = *(Motion::Transform*)(part + PartPlace);
        if (track.moved != step)
        {
            track.from = fresh || !track.visible ? now : track.to;
            track.moved = step;
        }
        track.to = now;
        track.placeSettled = true;
        track.moves = false;
        if (!visible || SamePlace(track.from, track.to)) return;

        float distance = Motion::Distance(track.from, track.to);
        track.moves = Motion::Continues(track.from, track.to, MoveLimit) &&
            !(*(bool (**)(BYTE*))(*(BYTE**)part + RemakesSlot))(part);
        if (track.moves) totals.furthest = fmaxf(totals.furthest, distance);
        else ++totals.jumps;
    }

    static double SinceStart()
    {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return (double)(now.QuadPart - lastFrame.QuadPart) / frequency.QuadPart;
    }

    // Each bone's parent, from the mesh. Without a usable list every bone stands alone.
    static void ReadParents(BYTE* mesh, int count, std::vector<int>& parents)
    {
        parents.assign(count, -1);
        BYTE* bones = *(BYTE**)(mesh + MeshBones);
        if (!bones || *(int*)(mesh + MeshBones + 8) != count) return;
        for (int i = 0; i < count; i++)
        {
            int parent = *(int*)(bones + MeshBoneSize * i + MeshBoneParent);
            if (parent < -1 || parent >= i)
            {
                parents.assign(count, -1);
                return;
            }
            parents[i] = parent;
        }
    }

    static void RecordPose(BYTE* part, Track& track, bool fresh, bool visible)
    {
        BYTE* leaderEntry = ObjectEntry(*(int*)(part + PartLeader));
        int leader = leaderEntry && *(BYTE**)leaderEntry ? *(int*)(part + PartLeader) : -1;
        BYTE* mesh = *(BYTE**)(part + PartMesh);
        int set = *(int*)(part + PartBoneSet);
        bool again = track.posed == step;
        track.posed = step;
        track.poseSettled = true;
        track.poses = track.apart = false;
        track.owner = *(BYTE**)(part + PartOwner);
        track.body = nullptr;
        track.leader = leader;
        unmatched = true;
        if (leader >= 0 || !mesh || (set & ~1))
        {
            track.poseTo.clear();
            return;
        }

        BoneList& bones = *(BoneList*)(part + PartBones + 16 * set);
        if (!bones.at || bones.count <= 0 || bones.count > 4096)
        {
            track.poseTo.clear();
            return;
        }
        bool continues = !fresh && track.visible && visible && track.mesh == mesh && track.poseTo.size() == (size_t)bones.count;
        if (!again) track.poseFrom.swap(track.poseTo);
        if (track.mesh != mesh || track.parents.size() != (size_t)bones.count) ReadParents(mesh, bones.count, track.parents);
        track.mesh = mesh;
        track.poseTo.assign(bones.at, bones.at + bones.count);
        if (!continues || track.poseFrom.size() != track.poseTo.size())
        {
            track.apart = visible;
            return;
        }

        // The game often swaps one drawn pose for another. When much of the body turns round or
        // lands far away there is nothing between the two worth showing.
        int changed = 0, apart = 0;
        float furthest = 0;
        for (int i = 0; i < bones.count; i++)
        {
            const Motion::Transform& from = track.poseFrom[i];
            const Motion::Transform& to = track.poseTo[i];
            if (SamePlace(from, to)) continue;
            ++changed;
            if (Motion::Continues(from, to, PoseLimit)) furthest = fmaxf(furthest, Motion::Distance(from, to));
            else ++apart;
        }
        track.poses = changed != 0;
        track.apart = apart * 4 > bones.count;
        if (!track.apart) totals.furthestPose = fmaxf(totals.furthestPose, furthest);
    }

    // A character is drawn as a body, a head, a weapon and so on. They all blend or all take the
    // new pose together, and the part with the most bones is taken as the body.
    static void MatchParts()
    {
        unmatched = false;
        bodies.clear();
        auto ready = [](const Track& track) { return track.character && track.posed == step && track.visible && track.owner && !track.poseTo.empty(); };
        for (BYTE* part : listed)
        {
            Track& track = tracks[part];
            track.body = nullptr;
            if (!ready(track)) continue;
            Track*& body = bodies[track.owner];
            if (!body || body->poseTo.size() < track.poseTo.size()) body = &track;
        }
        for (BYTE* part : listed)
        {
            Track& track = tracks[part];
            if (!ready(track)) continue;
            Track& body = *bodies[track.owner];
            if (&body == &track || body.apart) continue;
            if (!track.poses)
            {
                body.apart = track.apart;
                continue;
            }
            if (body.poseFrom.size() != body.poseTo.size() || Motion::Distance(track.to, body.to) > 1.0f) continue;
            track.holders.resize(track.poseTo.size());
            int lost = Motion::FindHolders(track.poseFrom.data(), track.poseTo.data(), track.parents.data(), (int)track.poseTo.size(), PoseLimit,
                body.poseFrom.data(), body.poseTo.data(), (int)body.poseTo.size(), track.holders.data());
            body.apart = lost * 4 > (int)track.poseTo.size();
            track.body = &body;
        }
        for (BYTE* part : listed)
        {
            Track& track = tracks[part];
            if (!ready(track) || !bodies[track.owner]->apart) continue;
            if (track.poses) ++totals.poseJumps;
            track.poses = false;
        }
    }

    // The pose to show in this frame.
    static Motion::Transform* MixPose(Track& track)
    {
        if (!track.poses) return track.poseTo.data();
        if (track.mixed == frame) return track.poseNow.data();
        track.mixed = frame;
        track.poseNow.resize(track.poseTo.size());
        Motion::Body body = {};
        if (track.body)
        {
            body = { track.body->poseFrom.data(), track.body->poseTo.data(), MixPose(*track.body), track.holders.data() };
        }
        Motion::BlendPose(track.poseFrom.data(), track.poseTo.data(), track.parents.data(), (int)track.poseTo.size(), PoseLimit, blend,
            track.poseNow.data(), track.body ? &body : nullptr);
        return track.poseNow.data();
    }

    static void Record(BYTE* part, BYTE state)
    {
        BYTE* type = *(BYTE**)(part + ObjectClass);
        Track& track = tracks[part];
        bool fresh = track.type != type || track.index != *(int*)(part + ObjectIndex);
        if (fresh)
        {
            bool wasListed = track.listed;
            track = {};
            track.listed = wasListed;
            track.index = *(int*)(part + ObjectIndex);
            track.type = type;
            track.leader = -1;
            track.placeSettled = track.poseSettled = true;
            track.drawn = IsA(part, PrimitiveClass);
            track.character = track.drawn && IsA(part, SkinnedClass);
            track.effect = track.drawn && !track.character && IsA(part, Particles::EffectClass);
        }
        if (!track.drawn) return;

        bool visible = *(BYTE**)(part + PartProxy) != nullptr;
        if (state & (Remade | Moved)) RecordPlace(part, track, fresh, visible);
        if (track.character && (state & (Remade | Posed))) RecordPose(part, track, fresh, visible);
        if (track.effect && (state & (Remade | Posed)))
        {
            Particles::Record(part, track.clouds, fresh || !track.visible);
            track.posed = step;
            track.poses = visible && Particles::Moves(track.clouds);
            track.poseSettled = true;
        }
        track.visible = visible;
        if (!track.listed)
        {
            track.listed = true;
            listed.push_back(part);
        }
    }

    // Puts every part where it belongs for this frame. Poses are all swapped before any is sent,
    // since clothes and hair can read them from the body they follow.
    static void SendBlends()
    {
        ++totals.frames;
        ++frame;
        size_t left = 0;
        for (BYTE* part : listed)
        {
            auto found = tracks.find(part);
            if (found != tracks.end() && Alive(part, found->second)) listed[left++] = part;
            else
            {
                if (found != tracks.end()) tracks.erase(found);
                unmatched = true;
            }
        }
        listed.resize(left);
        if (unmatched) MatchParts();

        bool cut = cutStep == step;
        int on = layers;
        swaps.clear();
        resends.clear();
        left = 0;
        for (size_t i = 0; i < listed.size(); i++)
        {
            BYTE* part = listed[i];
            Track& track = tracks[part];
            if (!*(BYTE**)(part + PartProxy)) track.placeSettled = track.poseSettled = true;
            else
            {
                if (track.moved == step && track.moves && !cut && (on & MoveLayer))
                {
                    Motion::Transform place = Motion::Blend(track.from, track.to, blend);
                    SendPlace(part, &place);
                    track.placeSettled = false;
                    ++totals.moved;
                }
                else if (!track.placeSettled)
                {
                    SendPlace(part, nullptr);
                    track.placeSettled = true;
                }

                if (track.character)
                {
                    if (track.posed == step && track.poses && !cut && (on & PoseLayer))
                    {
                        BoneList* bones = (BoneList*)(part + PartBones + 16 * *(int*)(part + PartBoneSet));
                        if (bones->count == (int)track.poseTo.size())
                        {
                            swaps.push_back({ (void**)&bones->at, bones->at });
                            resends.push_back(part);
                            bones->at = MixPose(track);
                            track.poseSettled = false;
                            ++totals.posed;
                        }
                    }
                    else if (!track.poseSettled && track.leader < 0)
                    {
                        resends.push_back(part);
                        track.poseSettled = true;
                    }
                }
                else if (track.effect)
                {
                    if (track.posed == step && track.poses && !cut && (on & (EffectLayer | CardLayer)))
                    {
                        BYTE** emitters = *(BYTE***)(part + Particles::Emitters);
                        int count = *(int*)(part + Particles::Emitters + 8);
                        for (int k = 0; emitters && k < count && k < (int)track.clouds.size(); k++)
                        {
                            BYTE* now = emitters[k] && (on & EffectLayer) ? Particles::Blended(emitters[k], track.clouds[k]) : nullptr;
                            if (!now) continue;
                            void** block = (void**)(emitters[k] + Particles::Block);
                            swaps.push_back({ block, *block });
                            *block = now;
                        }
                        resends.push_back(part);
                        track.poseSettled = false;
                    }
                    else if (!track.poseSettled)
                    {
                        resends.push_back(part);
                        track.poseSettled = true;
                    }
                }
            }

            if (track.moved == step || track.posed == step || !track.placeSettled || !track.poseSettled) listed[left++] = part;
            else track.listed = false;
        }
        listed.resize(left);

        size_t leaders = resends.size();
        for (size_t i = 0; i < left && leaders; i++)
        {
            Track& track = tracks[listed[i]];
            if (!track.character || track.leader < 0 || !*(BYTE**)(listed[i] + PartProxy)) continue;
            BYTE* entry = ObjectEntry(track.leader);
            auto leader = entry ? tracks.find(*(BYTE**)entry) : tracks.end();
            bool follows = leader != tracks.end() && !leader->second.poseSettled;
            if (!follows && track.poseSettled) continue;
            resends.push_back(listed[i]);
            track.poseSettled = !follows;
        }

        for (BYTE* part : resends) SendPose(part, tracks[part].character);
        for (const Swap& swap : swaps) *swap.at = swap.own;
    }

    static void SendAllHook(BYTE* from)
    {
        bool ours = active && from == world && GetCurrentThreadId() == thread;
        if (ours)
        {
            changes.clear();
            for (DWORD offset : ChangedParts)
            {
                BYTE** parts = *(BYTE***)(from + offset);
                int count = *(int*)(from + offset + 8);
                for (int i = 0; parts && i < count; i++)
                {
                    if (parts[i] && (parts[i][PartState] & Registered) && (parts[i][PartState] & (Remade | Moved | Posed)))
                    {
                        changes.push_back({ parts[i], parts[i][PartState] });
                    }
                }
            }
        }
        sendAll(from);
        if (!ours) return;

        for (const Change& change : changes) Record(change.part, change.state);
        if (showing) SendBlends();
    }

    // The engine reads the place out of the part at this offset and nothing else.
    static float* DrawMatrixHook(BYTE* part, float* out)
    {
        if (sending && part == sending) part = (BYTE*)&sendingPlace - PartPlace;
        return drawMatrix(part, out);
    }

    // Called with the camera's view before it is widened for the screen.
    static void BlendView(BYTE* view)
    {
        if (!showing) return;

        Motion::View now;
        memcpy(now.position, view, 24);
        now.angle = *(float*)(view + ViewAngle);
        now.width = *(float*)(view + ViewFlatWidth);
        if (viewStep != step)
        {
            bool follows = viewStep + 1 == step;
            viewFrom = follows ? viewTo : now;
            viewStep = step;
            viewTo = now;
            viewMoves = Motion::Continues(viewFrom, viewTo, ViewLimit, ViewTurnLimit);
            if (!viewMoves)
            {
                cutStep = step;
                ++totals.cuts;
            }
        }
        if (!viewMoves || view[ViewIsFlat] || !(layers & CameraLayer)) return;

        Motion::View mixed = Motion::Blend(viewFrom, viewTo, blend);
        memcpy(view, mixed.position, 24);
        *(float*)(view + ViewAngle) = mixed.angle;
    }

    // An extra frame draws the same flat pictures as the update before it.
    static void KeepDrawing()
    {
        auto lock = (CRITICAL_SECTION*)queueLock;
        EnterCriticalSection(lock);
        BYTE*& next = *(BYTE**)queueNext;
        BYTE*& head = *(BYTE**)queueHead;
        size_t used = next - queueStart;
        if (updating)
        {
            if (used > 0x200000) used = 0;
            kept.assign(queueStart, queueStart + used);
            keptHead = used ? head : nullptr;
        }
        else if (!used && !head && keptHead)
        {
            memcpy(queueStart, kept.data(), kept.size());
            next = queueStart + kept.size();
            head = keptHead;
        }
        LeaveCriticalSection(lock);
    }

    // Drawing goes by the engine's own frame number.
    static void Draw(BYTE* engine, bool show)
    {
        if (counting) *frameNumber = realNumber;
        redraw(engine, show);
        if (counting) *frameNumber = ownNumber;
    }

    static void RedrawHook(BYTE* engine, bool show)
    {
        if (!active || *(BYTE**)World != world)
        {
            Draw(engine, show);
            return;
        }

        // An update has run the fight by now, so its frame starts drawing late. The extra ones wait
        // until the same point, which keeps them evenly apart.
        if (updating) lead.Add(SinceStart());
        int wanted = request;
        double from = lead.Wait(wanted & 1023);
        while (SinceStart() < from) YieldProcessor();
        blend = timer.Blend(wanted & 1024 ? 0 : SinceStart() - lead.usual);

        KeepDrawing();
        float* times = (float*)(world + WorldTime);
        float own[3] = { times[0], times[2], times[4] };
        times[0] = Motion::Mix(worldBefore[0], own[0], blend);
        times[2] = Motion::Mix(worldBefore[1], own[1], blend);
        times[4] = own[2] * (float)(elapsed / Motion::Step);
        showing = true;
        Draw(engine, show);
        showing = false;
        times[0] = own[0];
        times[2] = own[1];
        times[4] = own[2];
    }

    static void CountedUpdate(BYTE* engine, float delta, bool idle)
    {
        realNumber = *frameNumber;
        *frameNumber = ++ownNumber;
        counting = true;
        update(engine, delta, idle);
        counting = false;
        *frameNumber = realNumber;
    }

    static void UpdateHook(BYTE* engine, float delta, bool idle)
    {
        if (!active || !paced)
        {
            if (numbered && *(BYTE**)World == numbered)
            {
                CountedUpdate(engine, delta, idle);
                return;
            }
            numbered = nullptr;
            update(engine, delta, idle);
            return;
        }

        paced = false;
        if (updateDue)
        {
            ++step;
            ++totals.steps;
            float* times = (float*)(world + WorldTime);
            worldBefore[0] = times[0];
            worldBefore[1] = times[2];
            double real = *frameTime;
            *frameTime = Motion::Step;
            updating = true;
            CountedUpdate(engine, (float)Motion::Step, idle);
            updating = false;
            *frameTime = real;
            return;
        }

        if (idle || *drawingOff || !*(BYTE**)renderer) return;
        (*(void (**)(BYTE*, bool))(*(BYTE**)engine + DrawSlot))(engine, true);
        BYTE* drawer = *(BYTE**)renderer;
        (*(void (**)(BYTE*))(*(BYTE**)drawer + AfterDrawSlot))(drawer);
    }

    static float LimitHook(BYTE* engine, float delta, bool smooth)
    {
        if (!pacing) return limit(engine, delta, smooth);
        return (float)(request.load() & 1023);
    }

    static void LogTotals()
    {
        if (totals.steps < 2 || totals.seconds <= 0) return;
        Log("Interpolation: %u updates and %u frames in %.2f s (%.2f and %.1f a second). Blended %u places and %u poses, "
            "furthest %.1f and %.1f. Left %u jumps, %u pose jumps and %u camera cuts alone. %zu parts known",
            totals.steps, totals.frames, totals.seconds, totals.steps / totals.seconds, totals.frames / totals.seconds,
            totals.moved, totals.posed, totals.furthest, totals.furthestPose, totals.jumps, totals.poseJumps, totals.cuts, tracks.size());
        Log("Interpolation: blended %u particles, furthest %.1f (%u with material values, %u with a picture sheet, %u circling, %u at the "
            "end of a ribbon), and moved %u graphics card effects on. Left %u of those and %u weapon trails or beams alone. Held %u menu and HUD updates back for the fight. "
            "Drawing starts %.2f ms into a frame",
            Particles::blended, Particles::furthest, Particles::valued, Particles::pictured, Particles::orbiting, Particles::grown,
            Particles::previewed, Particles::odd, Particles::others, totals.menusHeld, lead.usual * 1000);
        Particles::Tidy();
        // Forget effects the game has thrown away since the last time.
        for (auto it = tracks.begin(); it != tracks.end();)
        {
            if (Alive(it->first, it->second)) ++it;
            else
            {
                it = tracks.erase(it);
                unmatched = true;
            }
        }
        totals = {};
    }

    static void End(const char* why)
    {
        LogTotals();
        totals = {};
        Log("Interpolation off: %s", why);
        if (*(BYTE**)World == world)
        {
            for (BYTE* part : listed)
            {
                auto found = tracks.find(part);
                if (found == tracks.end() || !Alive(part, found->second) || !*(BYTE**)(part + PartProxy)) continue;
                if (!found->second.placeSettled) SendPlace(part, nullptr);
                if (!found->second.poseSettled) SendPose(part, found->second.character);
            }
        }
        active = paced = updateDue = false;
        vsync = -1;
        world = nullptr;
        bodies.clear();
        tracks.clear();
        listed.clear();
        kept.clear();
        keptHead = nullptr;
    }

    // Says why the game keeps its own timing, or nothing when extra frames are safe.
    static const char* Blocked(BYTE* engine)
    {
        if (request < 0) return "turned off in the settings";
        BYTE* at = *(BYTE**)World;
        BYTE* state = at ? *(BYTE**)(at + WorldGameState) : nullptr;
        BYTE* game = *(BYTE**)modeOwner;
        if (!game || !IsA(state, BattleStateClass) || !*(BYTE**)(state + BattleSimulation)) return "not in a fight";
        if (!WalkArea::Offline(ReadSession(game, state))) return "not an offline fight";
        if (!(engine[FixedRateFlag] & 0x40) || *(float*)(engine + FixedRate) != 60.0f) return "the game is not running at a fixed 60";
        if (!*(BYTE**)(at + WorldScene)) return "nothing to draw";
        return nullptr;
    }

    static void PaceHook(BYTE* engine)
    {
        const char* blocked = Blocked(engine);
        BYTE* at = *(BYTE**)World;
        if (active && (blocked || at != world)) End(blocked ? blocked : "the stage changed");
        if (blocked)
        {
            pace(engine);
            return;
        }

        int wanted = request;
        static int last;
        if (!active)
        {
            world = at;
            thread = GetCurrentThreadId();
            timer.Restart();
            lead = {};
            step += 2;
            if (numbered != at) ownNumber = *frameNumber - 1;
            numbered = at;
            totals = {};
            QueryPerformanceFrequency(&frequency);
            QueryPerformanceCounter(&lastFrame);
        }
        if (!active || wanted != last)
        {
            BYTE* game = *(BYTE**)modeOwner;
            char rate[32] = "without a limit";
            if (wanted & 1023) sprintf_s(rate, "limited to %d", wanted & 1023);
            Log("Interpolation on in mode %d: the fight stays at 60 updates a second, frames %s, VSync %s", game[0x2f0],
                rate, wanted & 1024 ? "on" : "off");
            last = wanted;
        }
        active = true;
        vsync = wanted >> 10;

        engine[FixedRateFlag] &= ~0x40;
        pacing = true;
        pace(engine);
        pacing = false;
        engine[FixedRateFlag] |= 0x40;

        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        elapsed = (double)(now.QuadPart - lastFrame.QuadPart) / frequency.QuadPart;
        lastFrame = now;
        updateDue = timer.Advance(elapsed);
        paced = true;
        totals.seconds += elapsed;
        if (totals.steps >= 600) LogTotals();
    }

    // The game's menus count on 60 of these a second whatever time they are given. More of them
    // makes a held direction repeat too soon and the HUD animate too fast.
    static void MenusHook(BYTE* widget, BYTE* place, double now, float delta)
    {
        if (!active || !(layers & MenuLayer) || GetCurrentThreadId() != thread) menus(widget, place, now, delta);
        else if (updateDue) menus(widget, place, now, (float)Motion::Step);
        else ++totals.menusHeld;
    }

    static bool PresentHook(BYTE* viewport, bool wait)
    {
        int wanted = vsync;
        if (wanted >= 0 && g_window && *(HWND*)(viewport + ViewportWindow) == g_window) wait = wanted != 0;
        return present(viewport, wait);
    }

    static void Install()
    {
        frameTime = (double*)AddressIn(FrameTime, 4, sizeof(double));
        frameNumber = (ULONGLONG*)AddressIn(FrameNumber, 3, sizeof(ULONGLONG));
        drawingOff = AddressIn(Drawing, 8, 1);
        renderer = AddressIn(Drawing, 41, sizeof(void*));
        queueStart = AddressIn(DrawQueue, 3, 0x1000);
        queueHead = AddressIn(DrawQueue, 10, sizeof(void*));
        queueLock = AddressIn(DrawQueue, 17, sizeof(CRITICAL_SECTION));
        queueNext = AddressIn(DrawQueue, 24, sizeof(void*));
        if (!modeOwner || !frameTime || AddressIn(FrameTime, 12, sizeof(double)) != (BYTE*)frameTime || !frameNumber ||
            AddressIn(FrameNumber, 13, sizeof(ULONGLONG)) != (BYTE*)frameNumber || !drawingOff || !renderer ||
            AddressIn(Drawing, 91, sizeof(void*)) != renderer || !queueStart || !queueHead || !queueLock || !queueNext)
        {
            Log("Interpolation unavailable, fights keep the game's own frame rate");
            return;
        }
        InstallFeature("Experimental VisualInterpolation", { Require(Training), Require(Route), Require(NetworkBattle),
            Require(BattleFlags), Require(Standby), Require(RoomWaiting), Require(LobbyTraining), Require(ReplayGuide), Require(TeamMode),
            Require(FrameTime), Require(FrameNumber), Require(Drawing), Require(WorldClock), Require(SendPart), Require(MovePart), Require(Bones),
            Require(DrawQueue), Require(PrimitiveClass), Require(SkinnedClass), Require(Particles::EffectClass),
            Require(Particles::SpritePacket), Require(Particles::MeshPacket), Require(Particles::Copied), Require(Particles::Steps),
            Require(Particles::Cleared), Require(Particles::Extended), Require(Particles::Orbited), Require(Particles::RibbonPacket), Require(Particles::Linked),
            Detour(Particles::CardPacket, &Particles::CardPacketHook, &Particles::cardPacket),
            Detour(DrawMatrix, &DrawMatrixHook, &drawMatrix), Detour(SendAll, &SendAllHook, &sendAll),
            Detour(Redraw, &RedrawHook, &redraw), Detour(Update, &UpdateHook, &update), Detour(Limit, &LimitHook, &limit),
            Detour(Menus, &MenusHook, &menus), Detour(Present, &PresentHook, &present), Detour(Pace, &PaceHook, &pace) });
    }
}
