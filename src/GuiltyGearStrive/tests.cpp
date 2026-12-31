#include <windows.h>
#include "WalkArea.h"
#include "Motion.h"
#include <atomic>
#include <cassert>
#include <initializer_list>
#include <unordered_map>
#include <vector>

// The parts of the fix the particles need.
struct Target
{
    const char *name, *bytes;
    bool inData;
    BYTE* at;
    int matches;
    const wchar_t* referencedText;
    int displacement;
};
static BYTE* g_base;
static void Log(const char*, ...) {}
static const char ClassGetter[] = "";
namespace Interpolation
{
    enum Layer { EffectLayer = 8, CardLayer = 16 };
    static unsigned step;
    static float blend;
    static bool active = true, updating;
    static std::atomic<int> layers{ 31 };
#include "Particles.h"
}

static bool Near(double a, double b, double by = 0.001) { return fabs(a - b) <= by; }

// Extra frames must never change how often the fight itself is updated.
static void TestClock()
{
    using namespace Motion;
    for (int rate : {61, 75, 120, 144, 165, 240, 500, 1200})
    {
        Clock clock;
        int updates = 0, seconds = 20;
        double shown = 0, before = -1;
        for (int frame = 0; frame < rate * seconds; frame++)
        {
            updates += clock.Advance(1.0 / rate);
            assert(clock.Blend() >= 0 && clock.Blend() < 1);
            shown = updates + clock.Blend();
            if (before >= 0) assert(Near(shown - before, 60.0 / rate, 0.0003));
            before = shown;
        }
        assert(abs(updates - 60 * seconds) <= 1);
    }

    // Slower than 60 runs one update a frame. A long stall is not caught up afterwards.
    Clock slow;
    for (int i = 0; i < 100; i++) assert(slow.Advance(1.0 / 40));
    Clock stalled;
    assert(stalled.Advance(5.0) && stalled.Blend() == 0 && !stalled.Advance(0.001));
    assert(Clock{}.Advance(-1.0) && Clock{}.Advance(NAN));

    assert(Rate("Unlimited") == 0 && Rate("unlimited") == 0 && Rate("61") == 61 && Rate("144") == 144 && Rate("500") == 500);
    for (const char* bad : {"", "0", "60", "501", "-120", "120.5", "120 ", "fast", "99999999999"}) assert(Rate(bad) == -1);
}

static void TestBlend()
{
    using namespace Motion;
    Transform a = {{0, 0, 0, 1}, {0, 0, 0, 7}, {1, 1, 1, 0}}, b = a;
    b.position[0] = 100; b.scale[1] = 1.2f;
    // A quarter turn round the third axis, written with the opposite sign.
    b.rotation[2] = -sinf(0.3f); b.rotation[3] = -cosf(0.3f);
    assert(Continues(a, b, 120) && !Continues(a, b, 99));
    Transform half = Blend(a, b, 0.5f);
    assert(Near(half.position[0], 50) && Near(half.scale[1], 1.1) && Near(half.rotation[2], sinf(0.15f)) && Near(half.rotation[3], cosf(0.15f)));
    Transform end = Blend(a, b, 1), start = Blend(a, b, 0);
    assert(Near(start.position[0], 0) && Near(end.position[0], 100) && Near(fabsf(end.rotation[2]), sinf(0.3f)));

    Transform flipped = a; flipped.scale[0] = -1;
    assert(!Continues(a, flipped, 120));
    Transform turned = a; turned.rotation[3] = 0; turned.rotation[1] = 1;
    assert(!Continues(a, turned, 120));
    Transform broken = a; broken.position[1] = NAN;
    assert(!Continues(a, broken, 120) && !Continues(broken, a, 120));

    View from = {{0, 0, 0}, {0, 179, 0}, 54, 512}, to = {{10, 0, 0}, {0, -179, 0}, 56, 512};
    assert(Continues(from, to, 150, 10) && !Continues(from, to, 5, 10) && !Continues(from, to, 150, 1));
    View mid = Blend(from, to, 0.5f);
    assert(Near(mid.position[0], 5) && Near(mid.turn[1], 180) && Near(mid.angle, 55));
}

static void TestPose()
{
    using namespace Motion;
    const float half = sqrtf(0.5f);
    auto near3 = [](const float* a, float x, float y, float z) { return Near(a[0], x, 0.001) && Near(a[1], y, 0.001) && Near(a[2], z, 0.001); };

    // An upper arm of 10 along x that turns a quarter round z, with a forearm of 10 and a hand.
    // The hand also turns right round, which is too much to blend.
    const int parents[] = {-1, 0, 1, 2};
    Transform from[4], to[4], out[4];
    for (int i = 0; i < 4; i++) from[i] = to[i] = {{0, 0, 0, 1}, {i ? 10.0f * (i - 1) + 5 : 0, 0, 0, 0}, {1, 1, 1, 0}};
    for (int i = 1; i < 4; i++)
    {
        to[i].rotation[2] = to[i].rotation[3] = half;
        to[i].position[0] = 5;
        to[i].position[1] = 10.0f * (i - 1);
    }
    to[3].rotation[0] = half; to[3].rotation[1] = half; to[3].rotation[2] = to[3].rotation[3] = 0;

    for (float t : {0.0f, 0.25f, 0.5f, 0.75f, 0.9999f})
    {
        BlendPose(from, to, parents, 4, 80, t, out);
        // Every joint keeps its length, and the arm swings through an arc.
        for (int i = 2; i < 4; i++) assert(Near(Distance(out[i], out[i - 1]), 10, 0.001));
        float turn = 2 * atan2f(out[1].rotation[2], out[1].rotation[3]);
        assert(near3(out[3].position, 5 + 20 * cosf(turn), 20 * sinf(turn), 0));
        if (t == 0.5f) assert(Near(turn, 3.14159265 / 4, 0.001));
    }
    BlendPose(from, to, parents, 4, 80, 0, out);
    assert(near3(out[2].position, 15, 0, 0));
    BlendPose(from, to, parents, 4, 80, 1, out);
    for (int i = 0; i < 4; i++)
    {
        assert(near3(out[i].position, to[i].position[0], to[i].position[1], to[i].position[2]));
        assert(Near(fabsf(Dot(out[i].rotation, to[i].rotation)), 1, 0.0001));
    }

    // A part shown or hidden by its size changes at once but stays on the limb.
    from[3].scale[0] = from[3].scale[1] = from[3].scale[2] = 0;
    BlendPose(from, to, parents, 4, 80, 0.5f, out);
    assert(Near(out[3].scale[0], 1) && Near(Distance(out[3], out[2]), 10, 0.001));
    // Nothing can be worked out below a parent of no size. It follows that parent.
    to[2].scale[0] = to[2].scale[1] = to[2].scale[2] = 0;
    BlendPose(from, to, parents, 4, 80, 0.5f, out);
    assert(Near(Distance(out[3], out[2]), Distance(to[3], to[2]), 0.001) && Usable(out[3]));

    // A sword held in that hand turns with it, along the arc, even when it turns too far to blend alone.
    // Its own first bone stays at the feet.
    for (int i = 0; i < 4; i++) from[i] = to[i] = {{0, 0, 0, 1}, {i ? 100.0f * i : 0, 0, 0, 0}, {1, 1, 1, 0}};
    for (int i = 1; i < 4; i++)
    {
        to[i].rotation[2] = to[i].rotation[3] = half;
        to[i].position[0] = 100;
        to[i].position[1] = 100.0f * (i - 1);
    }
    const int swordParents[] = {-1, 0, 1};
    Transform swordFrom[3] = {from[0], from[3], from[3]}, swordTo[3] = {to[0], to[3], to[3]}, sword[3];
    swordFrom[1].position[2] = swordTo[1].position[2] = 5;
    swordFrom[2].position[0] += 50;
    swordTo[2].position[1] += 50;
    int holders[3];
    assert(FindHolders(swordFrom, swordTo, swordParents, 3, 80, from, to, 4, holders) == 0);
    assert(holders[0] == OwnParent && holders[1] >= 1 && holders[2] == CarriedParent);
    BlendPose(from, to, parents, 4, 80, 0.5f, out);
    Body body = {from, to, out, holders};
    BlendPose(swordFrom, swordTo, swordParents, 3, 80, 0.5f, sword, &body);
    assert(near3(sword[1].position, out[3].position[0], out[3].position[1], 5));
    assert(Near(Distance(sword[2], out[3]), 50, 0.001) && Near(fabsf(Dot(sword[2].rotation, out[3].rotation)), 1, 0.0001));
    // Moved in the hand as well, nothing carries it.
    swordTo[1].position[0] -= 60;
    swordTo[2].position[0] -= 60;
    assert(FindHolders(swordFrom, swordTo, swordParents, 3, 80, from, to, 4, holders) == 2);
    assert(holders[1] == Nothing && holders[2] == Nothing);

    // A chain link that spins on the spot leaves the links below it where they hang.
    const int chainParents[] = {-1, 0, 1};
    Transform chainFrom[3], chainTo[3], chain[3];
    for (int i = 0; i < 3; i++) chainFrom[i] = chainTo[i] = {{0, 0, 0, 1}, {0, 0, -100.0f * i, 0}, {1, 1, 1, 0}};
    chainTo[1].rotation[0] = 1;
    chainTo[1].rotation[3] = 0;
    chainTo[2].position[0] = 4;
    for (float t : {0.0f, 0.5f, 0.9f})
    {
        BlendPose(chainFrom, chainTo, chainParents, 3, 80, t, chain);
        assert(fabsf(chain[2].position[0] - 4 * t) <= 3 && Near(chain[2].position[1], 0, 0.001) && Near(chain[2].position[2], -200, 0.001));
    }

    // Uneven sizes come back exactly.
    Transform parent = {{0.1f, 0.2f, 0.3f, 0}, {4, 5, 6, 0}, {2, -0.5f, 3, 0}}, bone = {{0.5f, -0.5f, 0.5f, 0.5f}, {7, -8, 9, 0}, {1, 2, -1, 0}}, apart;
    parent.rotation[3] = sqrtf(1 - 0.14f);
    assert(From(bone, parent, apart));
    Transform again = Onto(apart, parent);
    assert(near3(again.position, 7, -8, 9) && near3(again.scale, 1, 2, -1) && Near(fabsf(Dot(again.rotation, bone.rotation)), 1, 0.0001));
}

static void TestLead()
{
    using namespace Motion;
    // At 120 and 144 every frame should start drawing the same time after the last one.
    for (int rate : {120, 144, 165})
    {
        Clock clock;
        Lead lead;
        double before = 0, shownBefore = 0, updates = 0;
        for (int frame = 0; frame < rate * 10; frame++)
        {
            double start = frame / (double)rate;
            bool due = clock.Advance(1.0 / rate);
            updates += due;
            double ready = due ? 0.0021 + 0.0002 * (frame % 3) : 0.0001;
            if (due) lead.Add(ready);
            double late = fmax(ready, lead.Wait(rate));
            double at = start + late, shown = updates + clock.Blend(late - lead.usual);
            if (frame > rate)
            {
                assert(Near(at - before, 1.0 / rate, 0.0004));
                // The picture has moved on by exactly the time that passed.
                assert(Near(shown - shownBefore, (at - before) * 60, 0.03));
            }
            before = at;
            shownBefore = shown;
        }
    }
    Lead lead;
    lead.Add(5.0);
    lead.Add(NAN);
    assert(lead.usual <= Step / 2 && lead.Wait(240) <= 0.5 / 240 && lead.Wait(0) == 0);
}

// An emitter with room for four particles, laid out as the engine does it.
struct FakeEmitter
{
    alignas(16) BYTE body[0x300] = {};
    alignas(16) BYTE block[4 * 0x100] = {};
    BYTE* table[0x140 / 8 + 1] = {};
    WORD order[4] = { 2, 0, 1, 3 };
    BYTE code[4] = {};

    FakeEmitter()
    {
        using namespace Interpolation::Particles;
        table[PacketSlot / 8] = code;
        *(BYTE***)body = table;
        *(BYTE**)(body + Block) = block;
        *(WORD**)(body + Order) = order;
        *(int*)(body + Size) = 0x100;
        *(int*)(body + Room) = 4;
    }
    template<class T> T& At(int slot, int field) { return *(T*)(block + 0x100 * slot + field); }
    void Set(int slot, int number, float age, float x)
    {
        using namespace Interpolation::Particles;
        At<int>(slot, Number) = number | 0x20000000;
        At<float>(slot, Age) = age;
        At<float>(slot, Rate) = 2;
        At<float>(slot, OldPlace) = x - 3;
        At<float>(slot, Place) = x;
        At<float>(slot, Scale) = x / 10;
        At<float>(slot, Colour) = age;
    }
};

static void TestParticles()
{
    using namespace Interpolation;
    using namespace Interpolation::Particles;
    FakeEmitter emitter;
    SpritePacket.at = emitter.code;
    BYTE* list[] = { emitter.body };
    alignas(16) BYTE part[0x700] = {};
    *(BYTE***)(part + Emitters) = list;
    *(int*)(part + Emitters + 8) = 1;
    std::vector<Cloud> clouds;

    // Slot 2 holds a spark that moves, slot 0 one that is replaced by a new spark.
    step = 10;
    *(int*)(emitter.body + Count) = 2;
    emitter.Set(2, 7, 0.1f, 100);
    emitter.Set(0, 8, 0.9f, 500);
    emitter.At<float>(2, Turn) = 3.1f;
    Record(part, clouds, true);
    assert(!Moves(clouds) && !Blended(emitter.body, clouds[0]));

    step = 11;
    emitter.Set(2, 7, 0.2f, 110);
    emitter.At<float>(2, Turn) = -3.1f;
    emitter.Set(0, 9, 0.0f, 20);
    Record(part, clouds, false);
    assert(Moves(clouds));
    std::vector<BYTE> own(emitter.block, emitter.block + sizeof(emitter.block));
    for (float t : {0.0f, 0.5f, 0.9f})
    {
        blend = t;
        BYTE* now = Blended(emitter.body, clouds[0]);
        assert(now && now != emitter.block);
        auto value = [&](int slot, int field) { return *(float*)(now + 0x100 * slot + field); };
        assert(Near(value(2, Place), 100 + 10 * t) && Near(value(2, OldPlace), 97 + 10 * t));
        assert(Near(value(2, Age), 0.1 + 0.1 * t) && Near(value(2, Scale), 10 + t) && Near(value(2, Colour), 0.1 + 0.1 * t));
        // The short way round, through half a turn.
        assert(Near(fabs(remainder(value(2, Turn) - (3.1 + 0.08319 * t), 6.2831853)), 0, 0.001));
        assert(value(0, Place) == 20 && value(0, Age) == 0);
        assert(memcmp(own.data(), emitter.block, own.size()) == 0);
    }

    // A second send in the same update keeps the same pair.
    Record(part, clouds, false);
    blend = 0;
    assert(*(float*)(Blended(emitter.body, clouds[0]) + 0x200 + Place) == 100);
    // An update that never sent it, or another effect in its place, starts again.
    step = 13;
    emitter.Set(2, 7, 0.4f, 130);
    Record(part, clouds, false);
    assert(!Moves(clouds));
    step = 14;
    emitter.Set(2, 7, 0.1f, 140);
    Record(part, clouds, false);
    assert(!Moves(clouds));
    // Lists the engine is still setting up are left alone.
    *(int*)(emitter.body + Size) = 0x40;
    step = 15;
    Record(part, clouds, false);
    assert(!Moves(clouds) && !Blended(emitter.body, clouds[0]));
}

// The values only some particles have, at the places this emitter keeps them.
static void TestParticleExtras()
{
    using namespace Interpolation;
    using namespace Interpolation::Particles;
    FakeEmitter emitter;
    SpritePacket.at = emitter.code;
    BYTE* list[] = { emitter.body };
    alignas(16) BYTE part[0x700] = {};
    *(BYTE***)(part + Emitters) = list;
    *(int*)(part + Emitters + 8) = 1;

    const int values = 0x80, image = 0x90, push = 0x98, orbit = 0xA0;
    alignas(8) BYTE recipe[0x100] = {}, level[0x100] = {}, rules[0x100] = {}, first = 0, second = 0;
    BYTE *levels[] = { level }, *orbits[] = { &first, &second };
    struct { BYTE* key; int at, rest[3]; } known[] = { { &first, 0x20 }, { &second, orbit } };
    static_assert(sizeof(known[0]) == 24);
    *(BYTE**)(emitter.body + Recipe) = recipe;
    *(BYTE**)(emitter.body + Level) = level;
    *(BYTE***)(recipe + 0x40) = levels;
    *(void**)(recipe + 0x60) = known;
    *(int*)(recipe + 0x68) = 2;
    *(BYTE**)(level + 0x30) = rules;
    *(BYTE***)(level + 0x90) = orbits;
    *(int*)(level + 0x98) = 2;
    *(int*)(emitter.body + ValuesAt) = values;
    *(int*)(emitter.body + ImageAt) = image;
    *(int*)(emitter.body + PushAt) = push;
    *(int*)(emitter.body + Count) = 1;

    auto pair = [&](float imageFrom, float imageTo, BYTE order) {
        std::vector<Cloud> clouds;
        rules[0xA9] = order;
        auto set = [&](float by, float picture) {
            emitter.Set(2, 7, 0.1f, 100);
            for (int i = 0; i < 4; i++) emitter.At<float>(2, values + 4 * i) = by * (i + 1);
            emitter.At<float>(2, image) = picture;
            emitter.At<float>(2, push) = 77;
            emitter.At<float>(2, push + 4) = 10 * by;
            emitter.At<float>(2, orbit + 0x0C) = 20 * by;
            emitter.At<float>(2, orbit + 0x3C) = 20 * by - 5;
        };
        step = 10;
        set(0, imageFrom);
        Record(part, clouds, true);
        step = 11;
        set(1, imageTo);
        Record(part, clouds, false);
        assert(Moves(clouds));
        blend = 0.25f;
        BYTE* now = Blended(emitter.body, clouds[0]);
        assert(now);
        auto value = [&](int field) { return *(float*)(now + 0x200 + field); };
        for (int i = 0; i < 4; i++) assert(Near(value(values + 4 * i), 0.25 * (i + 1)));
        assert(value(push) == 77 && Near(value(push + 4), 2.5));
        assert(Near(value(orbit + 0x0C), 5) && Near(value(orbit + 0x3C), 0));
        return value(image);
    };
    assert(Near(pair(3, 4, 1), 3.25) && Near(pair(10, 12, 2), 10.5));
    // From the last picture to the first, and pictures picked at random.
    assert(pair(15, 0, 2) == 0 && pair(3, 4, 3) == 4 && pair(3, 4, 4) == 4);

    // Places outside the particle are not used.
    *(int*)(emitter.body + ValuesAt) = 0xF8;
    *(int*)(emitter.body + PushAt) = 0;
    known[1].at = 0xC0;
    Extras extras = ExtrasOf(emitter.body);
    assert(!extras.values && !extras.push && !extras.orbit);
    // Nor is an orbit the list does not have.
    known[1].at = orbit;
    assert(ExtrasOf(emitter.body).orbit == orbit + 0x0C);
    known[1].key = nullptr;
    assert(!ExtrasOf(emitter.body).orbit);
    *(BYTE**)(emitter.body + Level) = nullptr;
    extras = ExtrasOf(emitter.body);
    assert(!extras.image && !extras.orbit);
}

// A ribbon keeps its old points and adds new ones at the end that moves.
static void TestRibbons()
{
    using namespace Interpolation;
    using namespace Interpolation::Particles;
    FakeEmitter emitter;
    BYTE another = 0;
    SpritePacket.at = &another;
    RibbonPacket.at = emitter.code;
    BYTE* list[] = { emitter.body };
    alignas(16) BYTE part[0x700] = {};
    *(BYTE***)(part + Emitters) = list;
    *(int*)(part + Emitters + 8) = 1;
    const int links = 0xC0, none = 0x3FFF;
    *(int*)(emitter.body + LinksAt) = links;
    auto point = [&](int slot, int number, float age, float x, int older) {
        emitter.Set(slot, number, age, x);
        emitter.At<int>(slot, links) = 0x20000000 | 0x1234 << 14 | older;
    };
    std::vector<Cloud> clouds;

    // Two points, and room for no more.
    step = 10;
    *(int*)(emitter.body + Count) = 2;
    *(int*)(emitter.body + Room) = 3;
    point(2, 7, 0.1f, 100, none);
    point(0, 8, 0.0f, 110, 2);
    Record(part, clouds, true);
    assert(!Moves(clouds));

    // Two more are added in one update, one of them in new room.
    step = 11;
    *(int*)(emitter.body + Count) = 4;
    *(int*)(emitter.body + Room) = 4;
    point(2, 7, 0.2f, 101, none);
    point(0, 8, 0.1f, 111, 2);
    point(1, 9, 0.05f, 120, 0);
    point(3, 10, 0.0f, 130, 1);
    Record(part, clouds, false);
    assert(Moves(clouds));
    for (float t : { 0.0f, 0.5f, 0.9f })
    {
        blend = t;
        BYTE* now = Blended(emitter.body, clouds[0]);
        auto place = [&](int slot) { return *(float*)(now + 0x100 * slot + Place); };
        assert(Near(place(2), 100 + t) && Near(place(0), 110 + t));
        assert(Near(place(1), 110 + 10 * t) && Near(place(3), 110 + 20 * t));
        assert(emitter.At<float>(3, Place) == 130);
    }

    // The point everything hung on is gone, or the links go round in a ring: nothing to grow from.
    step = 12;
    for (int slot : { 0, 1, 2, 3 }) point(slot, 20 + slot, 0, 200.0f + slot, (slot + 1) % 4);
    Record(part, clouds, false);
    blend = 0;
    BYTE* now = Blended(emitter.body, clouds[0]);
    for (int slot : { 0, 1, 2, 3 }) assert(!now || *(float*)(now + 0x100 * slot + Place) == 200.0f + slot);

    // Without the links a new point stays where it is.
    *(int*)(emitter.body + LinksAt) = 0xF0;
    assert(!ExtrasOf(emitter.body).links);
    RibbonPacket.at = nullptr;
}

static struct { float real; int realTimes; float shown; int shownTimes; float passed; DWORD flags; } nextPacket;
static BYTE madePacket[0x200];
static BYTE* MakePacket(BYTE*, bool, int)
{
    using namespace Interpolation::Particles;
    *(float*)(madePacket + RealStep) = nextPacket.real;
    *(int*)(madePacket + RealTimes) = nextPacket.realTimes;
    *(float*)(madePacket + ShownStep) = nextPacket.shown;
    *(int*)(madePacket + ShownTimes) = nextPacket.shownTimes;
    *(float*)(madePacket + Passed) = nextPacket.passed;
    *(DWORD*)(madePacket + PacketFlags) = nextPacket.flags;
    return madePacket;
}

static void TestCardParticles()
{
    using namespace Interpolation;
    using namespace Interpolation::Particles;
    cardPacket = &MakePacket;
    BYTE plain[8], steps[8];
    const float dt = 1 / 60.0f, own = 1 / 30.0f;
    auto send = [](BYTE* emitter, float real, int realTimes, float shown, int shownTimes, float passed, DWORD flags) {
        nextPacket = { real, realTimes, shown, shownTimes, passed, flags };
        CardPacketHook(emitter, false, 0);
    };
    auto is = [](float real, int realTimes, float shown, int shownTimes) {
        return Near(*(float*)(madePacket + RealStep), real, 1e-6) && *(int*)(madePacket + RealTimes) == realTimes &&
            Near(*(float*)(madePacket + ShownStep), shown, 1e-6) && *(int*)(madePacket + ShownTimes) == shownTimes;
    };

    // Moves once per update. The update sends it twice, then two extra frames follow.
    step = 20; updating = true; blend = 0.25f;
    send(plain, dt, 1, own, 0, dt, 0);
    assert(is(dt, 1, dt * 0.25f, 1));
    send(plain, 0, 1, own, 0, 0, 0);
    assert(is(dt, 1, dt * 0.25f, 1));
    updating = false; blend = 0.75f;
    send(plain, 0, 1, own, 0, 0, 0);
    assert(is(0, 1, dt * 0.75f, 1));

    // Moves in steps of its own, with half a step left over that is already shown.
    step = 21; updating = true; blend = 0.25f;
    send(steps, own, 1, dt, 1, dt, 8);
    send(steps, own, 0, dt, 1, 0, 8);
    assert(is(own, 1, dt * 1.25f, 1));
    updating = false; blend = 0.5f;
    send(steps, own, 0, dt, 1, 0, 8);
    assert(is(own, 0, dt * 1.5f, 1));
    // Nothing left over, so nothing extra was shown.
    send(steps, own, 0, 0, 0, 0, 8);
    assert(is(own, 0, dt * 0.5f, 1));

    // An effect that was not updated stays where it is.
    step = 22; updating = true; blend = 0.5f;
    send(plain, 0, 1, own, 0, 0, 0);
    assert(is(0, 1, own, 0));
    // Only the test switch is off: the real particles still have to move.
    layers = 15; step = 23;
    send(plain, dt, 1, own, 0, dt, 0);
    send(plain, 0, 1, own, 0, 0, 0);
    assert(is(dt, 1, own, 0));
    layers = 31;
    // Particles that move by the shown step, or a step that makes no sense.
    step = 24;
    send(plain, 0, 0, dt, 1, dt, 0);
    assert(is(0, 0, dt, 1));
    send(steps, 0, 0, dt, 1, dt, 8);
    assert(is(0, 0, dt, 1));
    send(plain, 1, 1, own, 0, 1, 0);
    assert(is(1, 1, own, 0));
    Tidy();
    assert(flows.size() == 2);
    step = 700;
    Tidy();
    assert(flows.empty());
}

int main()
{
    TestParticles();
    TestParticleExtras();
    TestRibbons();
    TestCardParticles();
    TestClock();
    TestBlend();
    TestPose();
    TestLead();
    using namespace WalkArea;
    bool local[256]{};
    const int confirmed[] = {3, 6, 8, 12, 15, 19, 26, 28, 29};
    for (int mode : confirmed) local[mode] = true;
    for (int mode = 0; mode < 256; ++mode)
        for (int from = 0; from < 256; ++from)
        {
            bool team = mode == 28 || mode == 29;
            Session s{mode, from, 0, team, false, false, false};
            assert(Offline(s) == (local[mode] && (from == 14 || local[from])));
            s.team = !team;
            assert(!Offline(s));
        }
    for (int mode : confirmed)
        for (int route = 0; route < 256; ++route)
            for (int flags = 0; flags < 8; ++flags)
            {
                Session s{mode, 14, route, mode >= 28, bool(flags & 1), bool(flags & 2), bool(flags & 4)};
                assert(Offline(s) == (!flags && (route == 0 || route == 1 || route == 4)));
            }
    // Simulate a mode change before the previous battle has torn down.
    Session s{8, 14, 0, false, false, false, false};
    assert(Offline(s));
    s.standby = true;
    assert(!Offline(s));
    s = {22, 8, 0, false, true, false, false};
    assert(!Offline(s));
    s = {6, 14, 0, false, true, false, false};
    assert(!Offline(s));
    s.networkBattle = false;
    assert(Offline(s));
    s = {23, 6, 0, false, false, true, false};
    assert(!Offline(s));
    s.mode = 6;
    assert(!Offline(s));
    s.replay = false;
    assert(Offline(s));
    assert(!Percent("0", "100") && !Percent("1", "0"));
    assert(!Percent("01", "100") && !Percent("1", "101") && !Percent("1", "-1"));
    assert(!Percent("1", "25x") && Percent("1", "25") == 25);
    Bounds camera{2001000, 3537000}, stage{1600000, 4800000};
    auto check = [&](int w, int h, int p, int left, int right) {
        auto result = Expand(camera, stage, w, h, p);
        assert(result.left == left && result.right == right);
        auto mirror = Expand({-camera.right, -camera.left}, {-stage.right, -stage.left}, w, h, p);
        assert(mirror.left == -right && mirror.right == -left);
    };
    check(1600, 900, 100, camera.left, camera.right);
    check(1920, 1200, 100, camera.left, camera.right);
    check(3200, 0, 100, camera.left, camera.right);
    check(3200, 600, 0, camera.left, camera.right);
    check(2520, 1080, 100, 1761000, 3777000);
    check(3200, 900, 25, 1809000, 3729000);
    check(3200, 600, 25, 1617000, 3921000);
    check(3200, 600, 100, stage.left, stage.right);
}
