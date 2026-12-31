#pragma once

// Included inside Interpolation. An effect is a part with a list of emitters. Most emitters keep
// their particles in memory, and those are blended in a copy the emitter only has while the effect
// is being sent.
//
// The others live on the graphics card. The game moves the real particles there once per update,
// then draws a second copy that can have a step of its own. Extra frames use that step to show the
// particles part of the way to where the next update puts them. The real ones are left alone.
namespace Particles
{
    static Target SpritePacket = { "sprite particles", "48 89 6C 24 18 48 89 7C 24 20 41 56 48 83 EC 20 48 8B 01 0F B6 EA 48 8B 51 28 4C 8B F1 FF 90 18 01 00 00 84 C0 0F 84 ? ? ? ? 41 F6 86 E0 00 00 00 01 0F 84 ? ? ? ? B9 A0 01 00 00" };
    static Target MeshPacket = { "mesh particles", "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 40 48 8B 59 28 0F B6 EA 48 8B 01 48 8B D3 41 8B F0 48 8B F9 FF 90 18 01 00 00 84 C0 74 ? F6 87 E0 00 00 00 01 74 ? B9 88 01 00 00" };
    static Target RibbonPacket = { "ribbons", "48 89 5C 24 18 48 89 6C 24 20 41 56 48 83 EC 20 0F B6 EA 4C 8B F1 48 8B 49 10 33 D2 E8 ? ? ? ? 4D 8B 06 48 8B D0 49 8B CE 48 8B D8 41 FF 90 18 01 00 00 84 C0 0F 84 ? ? ? ? 41 F6 86 E0 00 00 00 01 0F 84 ? ? ? ? 48 89 74 24 30 B9 50 01 00 00" };
    static Target CardPacket = { "graphics card particles", "48 8B C4 55 56 41 54 41 56 48 8D A8 F8 FE FF FF 48 81 EC E8 01 00 00 4C 8B 71 28 44 0F B6 E2 48 8B F1 41 F6 46 2C 01 0F 84 ? ? ? ? F6 81 E0 00 00 00 01 0F 84 ? ? ? ? 48 8B 49 18" };
    // Where a packet is filled from the particles, and where the two steps go in the other kind.
    static Target Copied = { "particle copy", "44 8B 81 20 01 00 00 41 8B D8 0F AF 99 14 01 00 00 48 8D 4A 18 8B D3 E8 ? ? ? ? 48 8B 96 F0 00 00 00 48 8B 4F 28 4C 63 C3 E8 ? ? ? ? 4C 63 47 20 48 8B 96 F8 00 00 00" };
    static Target Steps = { "graphics card particle steps", "F3 44 0F 11 83 08 01 00 00 89 BB 0C 01 00 00 F3 0F 10 86 8C 02 00 00 F3 0F 58 86 88 02 00 00 F3 0F 11 83 10 01 00 00 C7 83 14 01 00 00 01 00 00 00 89 BE 8C 02 00 00 0F 86 ? ? ? ? F6 83 78 01 00 00 08 75 ? "
        "8B 83 10 01 00 00 F3 0F 10 83 08 01 00 00 89 83 08 01 00 00 F3 0F 11 83 10 01 00 00" };
    // An emitter's own real particles are cleared of their step once they have moved.
    static Target Cleared = { "graphics card particle update", "49 C7 46 68 00 00 00 00 49 C7 46 70 00 00 00 00 45 89 66 78" };
    // Where a packet says which extra values its particles have.
    static Target Extended = { "particle extras", "8B 46 3C 89 87 94 00 00 00 8B 46 40 89 87 98 00 00 00 8B 46 44 89 87 9C 00 00 00 8B 46 4C 89 87 A0 00 00 00 8B 46 38 89 87 A4 00 00 00" };
    static Target Orbited = { "particle orbits", "48 63 8D 98 00 00 00 85 C9 7E ? 48 8B 46 10 48 8D 54 24 ? 48 8D 58 60 48 8B 40 40 4C 8B 00 4D 8B 80 90 00 00 00 4D 8B 44 C8 F8 48 8B CB E8" };
    static Target Linked = { "ribbon links", "89 97 EC 00 00 00 8B 83 E0 01 00 00 89 87 D4 00 00 00 8B 83 E4 01 00 00 83 C0 02 89 87 D8 00 00 00 8B 83 E4 01 00 00 89 87 D0 00 00 00 8B 83 E8 01 00 00 89 87 E8 00 00 00 C7 87 DC 00 00 00 02 00 00 00 8B 43 30 89 87 E0 00 00 00 B0 01" };
    static Target EffectClass = { "effect", ClassGetter, false, nullptr, 0, L"ParticleSystemComponent", 0x40 };

    static constexpr DWORD Emitters = 0x600, PacketSlot = 0x120;
    static constexpr DWORD Block = 0xF0, Order = 0xF8, Size = 0x114, Count = 0x118, Room = 0x120;
    static constexpr DWORD Spins = 0x1E8, SpinAt = 0x1EC;
    static constexpr DWORD Recipe = 0x10, Level = 0x28, LinksAt = 0x30, ImageAt = 0x38, ValuesAt = 0x3C, PushAt = 0x4C;
    enum Field { OldPlace = 0x00, Age = 0x0C, Place = 0x10, Rate = 0x1C, Turn = 0x2C, Scale = 0x50, Number = 0x5C, Colour = 0x60, Smallest = 0x80 };
    enum Packet { RealStep = 0x108, RealTimes = 0x10C, ShownStep = 0x110, ShownTimes = 0x114, Passed = 0x118, PacketFlags = 0x178 };

    // Far enough for the fastest spark. The number says it is the same one, so this only stops bad values.
    static constexpr float SpeckLimit = 1000.0f;

    // One particle. The number counts up for each one an emitter makes.
    struct Speck
    {
        int number;
        float age, rate, turn;
        float place[3], size[3], colour[4], spin[3];
        float values[4], image, push, orbit[3];
        int older;
    };
    // Where a particle keeps what only some of them have: four numbers for its material, which
    // picture of a sheet it shows, a shift towards the camera, and how far it is from the point
    // it circles. A ribbon's points also say which one was laid down before them. Zero when it has none.
    struct Extras
    {
        int values, image, push, orbit, links;
    };
    struct Cloud
    {
        BYTE* emitter;
        unsigned step;
        bool card, moves;
        Extras extras;
        std::vector<Speck> from, to;
        std::vector<BYTE> now;
    };
    struct Flow
    {
        unsigned step;
        float time, real;
        int times;
    };

    static BYTE* (*cardPacket)(BYTE*, bool, int);
    static std::unordered_map<BYTE*, Flow> flows;
    static SRWLOCK flowLock = SRWLOCK_INIT;
    static unsigned blended, valued, pictured, orbiting, grown, previewed, odd, others;
    static float furthest;

    static bool Continues(const Speck& from, const Speck& to)
    {
        if (from.number != to.number || from.number < 0 || from.rate != to.rate || !(to.age >= from.age)) return false;
        float x = to.place[0] - from.place[0], y = to.place[1] - from.place[1], z = to.place[2] - from.place[2];
        return x * x + y * y + z * z <= SpeckLimit * SpeckLimit;
    }

    // A ribbon gets longer by adding points. This finds where it ended before a new one was added.
    static const float* EndBefore(const Cloud& cloud, int slot)
    {
        for (size_t i = 0; i < cloud.to.size(); i++)
        {
            slot = cloud.to[slot].older;
            if ((size_t)slot >= cloud.to.size() || (size_t)slot >= cloud.from.size()) return nullptr;
            if (Continues(cloud.from[slot], cloud.to[slot])) return cloud.from[slot].place;
        }
        return nullptr;
    }

    static float MixTurn(float from, float to, float by, float full)
    {
        float change = remainderf(to - from, full);
        return to - change * (1.0f - by);
    }

    static bool Fits(BYTE* emitter)
    {
        int size = *(int*)(emitter + Size), count = *(int*)(emitter + Count), room = *(int*)(emitter + Room);
        return *(BYTE**)(emitter + Block) && *(WORD**)(emitter + Order) && size >= Smallest && size <= 4096 && !(size & 15) &&
            count >= 0 && count <= room && room <= 65535;
    }

    static float* SpinOf(BYTE* emitter, BYTE* speck)
    {
        if (*(BYTE**)(*(BYTE**)emitter + PacketSlot) != MeshPacket.at || !emitter[Spins]) return nullptr;
        int at = *(int*)(emitter + SpinAt);
        const int current = 0x18;
        return at >= Smallest && at + 0x48 <= *(int*)(emitter + Size) ? (float*)(speck + at + current) : nullptr;
    }

    // The last orbit is the one a particle is drawn with.
    static int OrbitOf(BYTE* emitter)
    {
        BYTE *recipe = *(BYTE**)(emitter + Recipe), *level = *(BYTE**)(emitter + Level);
        BYTE** levels = recipe ? *(BYTE***)(recipe + 0x40) : nullptr;
        int count = level ? *(int*)(level + 0x98) : 0;
        if (!levels || !*levels || count <= 0 || count > *(int*)(*levels + 0x98)) return 0;
        BYTE* orbit = (*(BYTE***)(*levels + 0x90))[count - 1];
        BYTE* list = *(BYTE**)(recipe + 0x60);
        int known = *(int*)(recipe + 0x68);
        for (int i = 0; list && i < known && i < 1024; i++)
        {
            if (*(BYTE**)(list + 24 * i) == orbit) return *(int*)(list + 24 * i + 8);
        }
        return 0;
    }

    static Extras ExtrasOf(BYTE* emitter)
    {
        int size = *(int*)(emitter + Size);
        auto at = [&](int start, int length, int value) { return start >= Smallest && start + length <= size ? start + value : 0; };
        Extras extras = {};
        extras.values = at(*(int*)(emitter + ValuesAt), 0x10, 0);
        extras.push = at(*(int*)(emitter + PushAt), 8, 4);
        extras.orbit = at(OrbitOf(emitter), 0x48, 0x0C);
        if (*(BYTE**)(*(BYTE**)emitter + PacketSlot) == RibbonPacket.at) extras.links = at(*(int*)(emitter + LinksAt), 0x40, 0);
        // Pictures picked at random have nothing in between.
        BYTE* level = *(BYTE**)(emitter + Level);
        BYTE* rules = level ? *(BYTE**)(level + 0x30) : nullptr;
        const int inOrder = 1, inOrderMixed = 2;
        if (rules && (rules[0xA9] == inOrder || rules[0xA9] == inOrderMixed)) extras.image = at(*(int*)(emitter + ImageAt), 8, 0);
        return extras;
    }

    // Weapon trails and beams are drawn as they are. Says once where each kind comes from.
    static void NoteOther(BYTE* packet)
    {
        static BYTE* seen[8];
        ++others;
        for (BYTE*& at : seen)
        {
            if (at == packet) return;
            if (at) continue;
            at = packet;
            Log("Interpolation: an effect made at +0x%llX is a weapon trail or beam and is drawn as the game left it", (unsigned long long)(packet - g_base));
            return;
        }
    }

    static void Record(BYTE* part, std::vector<Cloud>& clouds, bool fresh)
    {
        BYTE** emitters = *(BYTE***)(part + Emitters);
        int count = *(int*)(part + Emitters + 8);
        clouds.resize(emitters && count > 0 && count <= 256 ? count : 0);
        for (size_t i = 0; i < clouds.size(); i++)
        {
            Cloud& cloud = clouds[i];
            BYTE* emitter = emitters[i];
            BYTE* packet = emitter ? *(BYTE**)(*(BYTE**)emitter + PacketSlot) : nullptr;
            bool known = packet == SpritePacket.at || packet == MeshPacket.at || packet == RibbonPacket.at;
            bool same = !fresh && cloud.emitter == emitter;
            cloud.card = packet == CardPacket.at;
            cloud.moves = false;
            if (packet && !known && !cloud.card && *(int*)(emitter + Count) > 0) NoteOther(packet);
            if (!known || !Fits(emitter))
            {
                cloud.from.clear();
                cloud.to.clear();
                cloud.emitter = emitter;
                cloud.step = 0;
                continue;
            }

            if (!same || cloud.step != step)
            {
                cloud.from.swap(cloud.to);
                if (!same || cloud.step + 1 != step) cloud.from.clear();
            }
            cloud.emitter = emitter;
            cloud.step = step;
            cloud.extras = ExtrasOf(emitter);
            const Extras& extras = cloud.extras;

            BYTE* block = *(BYTE**)(emitter + Block);
            WORD* order = *(WORD**)(emitter + Order);
            int size = *(int*)(emitter + Size), room = *(int*)(emitter + Room);
            Speck none = {};
            none.number = none.older = -1;
            cloud.to.assign(room, none);
            for (int k = 0; k < *(int*)(emitter + Count); k++)
            {
                if (order[k] >= room) continue;
                BYTE* at = block + size * order[k];
                Speck& speck = cloud.to[order[k]];
                speck.number = *(int*)(at + Number) & 0xFFFFFF;
                speck.age = *(float*)(at + Age);
                speck.rate = *(float*)(at + Rate);
                speck.turn = *(float*)(at + Turn);
                memcpy(speck.place, at + Place, sizeof(speck.place));
                memcpy(speck.size, at + Scale, sizeof(speck.size));
                memcpy(speck.colour, at + Colour, sizeof(speck.colour));
                if (float* spin = SpinOf(emitter, at)) memcpy(speck.spin, spin, sizeof(speck.spin));
                if (extras.values) memcpy(speck.values, at + extras.values, sizeof(speck.values));
                if (extras.image) speck.image = *(float*)(at + extras.image);
                if (extras.push) speck.push = *(float*)(at + extras.push);
                if (extras.orbit) memcpy(speck.orbit, at + extras.orbit, sizeof(speck.orbit));
                if (extras.links) speck.older = *(int*)(at + extras.links) & 0x3FFF;
                if (!cloud.moves && order[k] < cloud.from.size() && Continues(cloud.from[order[k]], speck) &&
                    memcmp(&cloud.from[order[k]], &speck, sizeof(speck)) != 0)
                {
                    cloud.moves = true;
                }
                if (extras.links && !cloud.from.empty()) cloud.moves = true;
            }
        }
    }

    // Says whether an effect has anything that differs between this frame and the last.
    static bool Moves(const std::vector<Cloud>& clouds)
    {
        for (const Cloud& cloud : clouds)
        {
            if (cloud.moves || cloud.card) return true;
        }
        return false;
    }

    // Fills a blended copy of an emitter's particles, or returns nothing when it should stay as it is.
    static BYTE* Blended(BYTE* emitter, Cloud& cloud)
    {
        if (!cloud.moves || cloud.emitter != emitter || !Fits(emitter)) return nullptr;
        int size = *(int*)(emitter + Size), room = *(int*)(emitter + Room);
        if (cloud.to.size() != (size_t)room) return nullptr;
        BYTE* block = *(BYTE**)(emitter + Block);
        WORD* order = *(WORD**)(emitter + Order);
        cloud.now.assign(block, block + size * room);
        const Extras& extras = cloud.extras;
        for (int k = 0; k < *(int*)(emitter + Count); k++)
        {
            int slot = order[k];
            if (slot >= room) continue;
            const Speck& to = cloud.to[slot];
            BYTE* at = cloud.now.data() + size * slot;
            // The list gets longer when an effect needs more room.
            bool known = (size_t)slot < cloud.from.size();
            if (!known || !Continues(cloud.from[slot], to))
            {
                const float* end = extras.links ? EndBefore(cloud, slot) : nullptr;
                for (int i = 0; end && i < 3; i++) ((float*)(at + Place))[i] += (end[i] - to.place[i]) * (1.0f - blend);
                grown += end != nullptr;
                continue;
            }
            const Speck& from = cloud.from[slot];
            for (int i = 0; i < 3; i++)
            {
                // Streaks point from the old place to the new one, so both move together.
                float back = (from.place[i] - to.place[i]) * (1.0f - blend);
                ((float*)(at + Place))[i] += back;
                ((float*)(at + OldPlace))[i] += back;
                ((float*)(at + Scale))[i] = Motion::Mix(from.size[i], to.size[i], blend);
                furthest = fmaxf(furthest, fabsf(from.place[i] - to.place[i]));
            }
            for (int i = 0; i < 4; i++) ((float*)(at + Colour))[i] = Motion::Mix(from.colour[i], to.colour[i], blend);
            *(float*)(at + Age) = Motion::Mix(from.age, to.age, blend);
            *(float*)(at + Turn) = MixTurn(from.turn, to.turn, blend, 6.2831853f);
            if (float* spin = SpinOf(emitter, at))
            {
                for (int i = 0; i < 3; i++) spin[i] = MixTurn(from.spin[i], to.spin[i], blend, 360.0f);
            }
            for (int i = 0; extras.values && i < 4; i++) ((float*)(at + extras.values))[i] = Motion::Mix(from.values[i], to.values[i], blend);
            if (extras.push) *(float*)(at + extras.push) = Motion::Mix(from.push, to.push, blend);
            for (int i = 0; extras.orbit && i < 3; i++)
            {
                const int last = 0x30;
                float back = (from.orbit[i] - to.orbit[i]) * (1.0f - blend);
                *(float*)(at + extras.orbit + 4 * i) += back;
                *(float*)(at + extras.orbit + last + 4 * i) += back;
            }
            // A sheet that starts again goes a long way back, and has nothing in between either.
            float ahead = to.image - from.image;
            if (extras.image && ahead >= -1 && ahead <= 4) *(float*)(at + extras.image) = Motion::Mix(from.image, to.image, blend);
            ++blended;
            valued += extras.values != 0;
            pictured += extras.image != 0;
            orbiting += extras.orbit != 0;
        }
        return cloud.now.data();
    }

    static BYTE* CardPacketHook(BYTE* emitter, bool selected, int level)
    {
        BYTE* packet = cardPacket(emitter, selected, level);
        if (!packet || !active) return packet;

        // Some emitters move in steps of their own and show what is left over on top. The rest
        // move once per update and show nothing extra.
        const DWORD ownSteps = 8;
        float passed = *(float*)(packet + Passed);
        bool own = (*(DWORD*)(packet + PacketFlags) & ownSteps) != 0;
        int& times = *(int*)(packet + ShownTimes);
        float& shown = *(float*)(packet + ShownStep);
        if (!(passed >= 0 && passed <= 0.05f) || (own ? !(*(float*)(packet + RealStep) > 0) : times != 0))
        {
            static int said;
            if (++odd && said < 8)
            {
                ++said;
                Log("Interpolation: left a graphics card effect alone. Steps %.4f x %d and %.4f x %d, passed %.4f, own steps %d",
                    *(float*)(packet + RealStep), *(int*)(packet + RealTimes), shown, times, passed, own);
            }
            return packet;
        }

        AcquireSRWLockExclusive(&flowLock);
        Flow& flow = flows[emitter];
        if (flow.step != step || passed > 0)
        {
            flow = { step, passed, *(float*)(packet + RealStep), *(int*)(packet + RealTimes) };
        }
        else if (updating)
        {
            // Sent twice in one update, and the first packet has not been used yet. This one takes
            // its place, so it has to move the real particles too.
            *(float*)(packet + RealStep) = flow.real;
            *(int*)(packet + RealTimes) = flow.times;
        }
        float ahead = layers & CardLayer ? flow.time * blend : 0;
        ReleaseSRWLockExclusive(&flowLock);
        if (ahead > 0)
        {
            shown = ahead + (times ? shown : 0);
            times = 1;
            ++previewed;
        }
        return packet;
    }

    static void Tidy()
    {
        AcquireSRWLockExclusive(&flowLock);
        for (auto at = flows.begin(); at != flows.end();)
        {
            if (step - at->second.step > 600) at = flows.erase(at);
            else ++at;
        }
        ReleaseSRWLockExclusive(&flowLock);
        blended = valued = pictured = orbiting = grown = previewed = odd = others = 0;
        furthest = 0;
    }
}
