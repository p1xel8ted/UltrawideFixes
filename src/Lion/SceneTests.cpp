#include "../Native/NativeLog.h"
#include <intrin.h>
#include <cstdlib>
#include <new>
static BYTE* g_base;
static bool ReadableImageRange(LONGLONG, size_t) { return false; }
#include "Interpolation.h"

static bool keepGoing;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #expr); if (!keepGoing) std::exit(1); } } while (0)

// Runs the smoothing on a made-up scene. Only the addresses and offsets it
// reads are filled in, and the game's two calls are replaced by our own.
using namespace Interpolation;

static BYTE world[1024], names[4096], *objects[256 * 3];
static int nameEnd = 2;
static BYTE* pending[64];
static int pendingCount;

template<typename T> static void Set(BYTE* at, size_t offset, T value) { memcpy(at + offset, &value, sizeof(value)); }
static BYTE* Page(DWORD rva, size_t size = 16)
{
    CHECK(VirtualAlloc(g_base + rva, size, MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    return g_base + rva;
}
static DWORD Name(const char* text)
{
    const DWORD at = nameEnd;
    const size_t n = strlen(text);
    Set(names, at * 2, WORD(n << 6));
    memcpy(names + at * 2 + 2, text, n);
    nameEnd += int(n + 5) / 2;
    return at;
}
static void Jump(DWORD rva, void* to)
{
    auto at = Page(rva);
    const BYTE code[] = { 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0 };
    memcpy(at, code, sizeof(code));
    Set(at, 2, to);
}

struct alignas(16) Block { BYTE at[2048]; };
struct Type { alignas(16) BYTE at[256]{}; };
static Type skinnedType, effectType, plainType;
static Block parts_[8]{};
static BYTE* Component(int i, Type& type, int index)
{
    auto p = parts_[i].at;
    memset(p, 0, sizeof(Block));
    Set(p, 0xC, index);
    Set(p, 0x10, type.at);
    p[0x88] = 3;
    const Transform place{ { 0, 0, 0, 1 }, { 0, 0, 0 }, 0, { 1, 1, 1 }, 0 };
    Set(p, 0x1D0, place);
    memset(objects + 3 * index, 0, 24);
    objects[3 * index] = p;
    return p;
}
static void Move(BYTE* p, double y) { Set(p, 0x1F8, y); }
static double Y(BYTE* p) { return Read<double>(p, 0x1F8); }
static void Ask(std::initializer_list<BYTE*> list)
{
    pendingCount = 0;
    for (auto p : list) pending[pendingCount++] = p;
}

// What the renderer was given.
struct Given { BYTE* p; double y; float particle; BYTE* buffer; double turn; Transform bone; };
static std::vector<Given> given;
static BYTE* breakOn;
static void Sent(BYTE* p)
{
    if (p == breakOn) *reinterpret_cast<volatile int*>(8) = 1;
    Given g{ p, Y(p), 0, nullptr, Read<double>(p, 0x1E0), {} };
    if (Ref(p, 0x10) == skinnedType.at) g.bone = Read<Transform>(Ref(p, 0x5D8), 96);
    auto list = Ref(p, 0x10) == effectType.at ? Ref(Ref(Ref(p, 0x620), 0x30), 0x108) : nullptr;
    if (list)
    {
        g.buffer = Ref(Ref(Ref(list, 0), 0x10), 0x78);
        g.particle = *reinterpret_cast<float*>(Ref(g.buffer, 0x18) + Read<int>(g.buffer, 0x128));
    }
    given.push_back(g);
}
static void Flushed(BYTE*) {}

// One picture. The fight is at a whole update plus a part of the next.
static void Picture(int frame, double part)
{
    given.clear();
    active = true;
    ++engineFrame;
    phase = Interpolation::clock.Next(frame, frame + part);
    Set(world, 712, static_cast<void*>(pending));
    Set(world, 720, pendingCount);
    Draw();
}
static const Given* To(BYTE* p)
{
    const Given* found = nullptr;
    for (auto& g : given)
    {
        if (g.p != p) continue;
        CHECK(!found);
        found = &g;
    }
    return found;
}
static bool Close(double a, double b) { return std::abs(a - b) < 1e-4; }

// An effect with one emitter of two particles: age, then position.
struct Effect
{
    alignas(16) BYTE controller[64]{}, system[0x120]{}, emitter[0xE0]{}, set[0x80]{}, compiled[0x40]{}, buffer[0x150]{};
    alignas(16) float floats[4 * 4]{};
    int ids[4]{ 1, 2 };
    void* list[2]{};
    alignas(16) DWORD variables[9]{};
    alignas(16) WORD places[3][16]{};

    void Fill(BYTE* p)
    {
        const DWORD named[] = { Name("Age"), Name("Position"), Name("UniqueID") };
        for (int i = 0; i < 3; ++i) variables[3 * i] = named[i];
        places[0][4] = 1;
        places[1][0] = 1;
        places[1][4] = 3;
        Set(compiled, 0, static_cast<void*>(variables));
        Set(compiled, 8, 3);
        Set(compiled, 0x10, static_cast<void*>(places));
        Set(compiled, 0x18, 3);
        Set(compiled, 0x2C, 4);
        Set(buffer, 0x18, static_cast<void*>(floats));
        Set(buffer, 0x20, int(sizeof(floats)));
        Set(buffer, 0x28, static_cast<void*>(ids));
        Set(buffer, 0x30, int(sizeof(ids)));
        Set(buffer, 0x120, 2);
        Set(buffer, 0x128, 16);
        Set(buffer, 0x12C, 16);
        Set(set, 8, static_cast<void*>(compiled));
        Set(set, 0x78, static_cast<void*>(buffer));
        Set(emitter, 0x10, static_cast<void*>(set));
        list[0] = emitter;
        Set(system, 0x108, static_cast<void*>(list));
        Set(system, 0x110, 1);
        Set(controller, 0x30, static_cast<void*>(system));
        Set(p, 0x620, static_cast<void*>(controller));
    }
    void Move(float x) { floats[4] = floats[5] = x; }
};

static void CheckPlaces()
{
    auto p = Component(0, plainType, 5);
    Ask({ p });
    Picture(1, 0.5);
    Move(p, 10);
    Picture(2, 0.25);
    // A quarter of the way along, and the real place is back afterwards.
    CHECK(To(p) && Close(To(p)->y, 2.5) && Y(p) == 10);
    Ask({});
    Picture(2, 0.75);
    CHECK(To(p) && Close(To(p)->y, 7.5) && Y(p) == 10);
    // It stopped, so it is sent once more at its real place and then left out.
    Picture(3, 0.25);
    CHECK(To(p) && To(p)->y == 10);
    Picture(3, 0.75);
    CHECK(!To(p));
    // Moved across the stage.
    Move(p, 900);
    Ask({ p });
    Picture(4, 0.5);
    CHECK((!To(p) || To(p)->y == 900) && Y(p) == 900);
    Forget();
}

// A stage that films itself makes the engine send everything first, once or
// more, and the list is empty or half full by the time the picture is built.
static bool Niagara(BYTE*, BYTE* w) { return w == world; }
static void Film()
{
    Set(g_base + FrameRva, 0, engineFrame + 1);
    Set(world, 712, static_cast<void*>(pending));
    Set(world, 720, pendingCount);
    auto entry = Ref(Ref(g_base, BeforeSendRva), 16);
    CHECK((*reinterpret_cast<BeforeSend**>(entry))[12](entry, world));
}
static void CheckEarly()
{
    static void* table[13];
    static void* other[1] = { table + 1 };
    static void* entry[4] = { Page(NiagaraCallRva, sizeof(table)) };
    static void* list[4] = { other, reinterpret_cast<void*>(2), entry, reinterpret_cast<void*>(2) };
    table[12] = reinterpret_cast<void*>(Niagara);
    memcpy(g_base + NiagaraCallRva, table, sizeof(table));
    Set(Page(BeforeSendRva), 0, static_cast<void*>(list));
    Set(g_base + BeforeSendRva, 8, 2);
    Page(FrameRva);
    WatchSends();
    CHECK(other[0] == table + 1);

    auto p = Component(0, plainType, 5), q = Component(2, plainType, 8);
    Ask({ p, q });
    Picture(1, 0.5);
    Move(p, 10);
    Move(q, 20);
    Film();
    Film();
    // One moved again after the stage was filmed.
    Move(q, 40);
    Ask({ q });
    Picture(2, 0.25);
    CHECK(To(p) && Close(To(p)->y, 2.5) && Y(p) == 10);
    CHECK(To(q) && Close(To(q)->y, 10) && Y(q) == 40);
    // The usual send after the picture is not an early one.
    Set(g_base + FrameRva, 0, engineFrame);
    Set(world, 720, 1);
    auto entryNow = static_cast<BYTE*>(list[2]);
    (*reinterpret_cast<BeforeSend**>(entryNow))[12](entryNow, world);
    CHECK(early.empty());
    // Gone before the picture was built.
    Move(p, 20);
    Ask({ p });
    Film();
    objects[3 * 5] = nullptr;
    auto gone = static_cast<BYTE*>(VirtualAlloc(nullptr, sizeof(Block), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    memcpy(gone, q, sizeof(Block));
    Set(gone, 0xC, 9);
    objects[3 * 9] = gone;
    Ask({ gone });
    Film();
    objects[3 * 9] = nullptr;
    VirtualFree(gone, 0, MEM_RELEASE);
    Ask({});
    Picture(3, 0.5);
    CHECK(!To(p) && !fault[0]);
    Forget();
}

// The engine can put a new object where a moving one used to be.
static void CheckReplaced()
{
    auto p = Component(0, plainType, 5);
    Ask({ p });
    Picture(1, 0.5);
    Move(p, 10);
    Picture(2, 0.5);
    CHECK(To(p) && Close(To(p)->y, 5));
    Component(0, plainType, 6);
    Move(p, 100);
    Picture(3, 0.5);
    CHECK(Y(p) == 100);
    Move(p, 110);
    Picture(4, 0.5);
    CHECK(To(p) && Close(To(p)->y, 105) && Y(p) == 110);
    CHECK(moving.size() == 1);
    Forget();
}

// Clothes that follow a moving body, swapped for others in the same place.
static void CheckFollower()
{
    static Transform bones[2][4]{};
    auto body = Component(3, skinnedType, 9), clothes = Component(4, skinnedType, 10);
    auto dress = [&](BYTE* p, Transform* pose, int leader) {
        Set(p, 0x5D8, static_cast<void*>(pose));
        Set(p, 0x5E0, 4);
        Set(p, 0x578, leader);
    };
    for (auto& set : bones) for (auto& b : set) b = { { 0, 0, 0, 1 }, { 0, 0, 0 }, 0, { 1, 1, 1 }, 0 };
    dress(body, bones[0], 0);
    dress(clothes, bones[1], 9);
    Ask({ body, clothes });
    Picture(1, 0.5);
    bones[0][1].position.x = 10;
    Move(clothes, 10);
    Picture(2, 0.5);
    CHECK(To(body) && To(clothes) && Close(To(clothes)->y, 5) && bones[0][1].position.x == 10);
    dress(Component(4, skinnedType, 11), bones[1], 9);
    Move(clothes, 50);
    bones[0][1].position.x = 20;
    Picture(3, 0.5);
    CHECK(To(clothes) && Y(clothes) == 50);
    Move(clothes, 60);
    bones[0][1].position.x = 30;
    Picture(4, 0.5);
    CHECK(moving.size() == 2);
    CHECK(To(clothes) && Close(To(clothes)->y, 55) && Y(clothes) == 60);
    Forget();
}

// Turning to face the other way moves no bone far, but halfway between the two
// the body would be flat.
static void CheckTurn()
{
    static Transform bones[4]{};
    for (auto& b : bones) b = { { 0, 0, 0, 1 }, { 30, 0, 0 }, 0, { 1, 1, 1 }, 0 };
    auto body = Component(3, skinnedType, 12);
    Set(body, 0x5D8, static_cast<void*>(bones));
    Set(body, 0x5E0, 4);
    Ask({ body });
    Picture(1, 0.5);
    for (auto& b : bones) b.position.x = 24;
    Picture(2, 0.5);
    CHECK(To(body) && Close(To(body)->bone.position.x, 27));
    for (auto& b : bones)
    {
        b.position.x = -24;
        b.rotation = { 0, 0, 1, 0 };
    }
    Picture(3, 0.5);
    CHECK(!To(body) || (To(body)->bone.position.x == -24 && To(body)->bone.rotation.z == 1));
    // The same turn made by the whole fighter.
    Set(body, 0x1D0, Transform{ { 0, 0, 1, 0 }, { 0, 0, 0 }, 0, { 1, 1, 1 }, 0 });
    Picture(4, 0.5);
    CHECK(!To(body) || To(body)->turn == 1);
    Forget();
}

static void CheckParticles()
{
    auto p = Component(1, effectType, 7);
    static Effect e;
    e.Fill(p);
    Ask({ p });
    e.Move(1);
    Picture(1, 0.5);
    e.Move(3);
    Picture(2, 0.5);
    CHECK(To(p) && To(p)->particle == 2 && To(p)->buffer != e.buffer);
    CHECK(Ref(e.set, 0x78) == e.buffer && e.floats[4] == 3);
    // One of its emitters has nothing alive.
    Set(e.buffer, 0x120, 0);
    Move(p, 10);
    Picture(3, 0.5);
    CHECK(!fault[0] && To(p) && Close(To(p)->y, 5) && To(p)->buffer == e.buffer);
    // Off screen effects can finish without another word.
    Ask({});
    Set(p, 0x620, static_cast<void*>(nullptr));
    objects[3 * 7] = nullptr;
    Picture(2, 0.9);
    CHECK(!To(p));
    Forget();
}

// Another effect can load where an old one was, with its columns in another order.
static void CheckReloaded()
{
    auto p = Component(1, effectType, 13);
    static Effect e;
    e.Fill(p);
    Ask({ p });
    e.Move(10);
    Picture(1, 0.5);
    e.Move(20);
    Picture(2, 0.5);
    CHECK(To(p) && Close(To(p)->particle, 15));
    Forget();
    // Position first, then the age, in what used to be the x column's place.
    e.places[0][4] = 1;
    e.places[0][0] = 3;
    e.places[1][0] = 0;
    for (int i = 0; i < 16; ++i) e.floats[i] = 0;
    Picture(3, 0.5);
    e.floats[4] = e.floats[5] = 8;
    e.floats[12] = e.floats[13] = 1;
    Picture(4, 0.5);
    CHECK(To(p) && Close(To(p)->particle, 4));
    CHECK(To(p) && Close(reinterpret_cast<float*>(Ref(To(p)->buffer, 0x18))[12], 1));
    Forget();
}

// The first particles can turn up between updates. That is not movement.
static void CheckLateStart()
{
    auto p = Component(1, effectType, 7);
    static Effect e;
    e.Fill(p);
    Set(e.buffer, 0x120, 0);
    e.Move(1);
    Ask({ p });
    Picture(1, 0.2);
    Set(e.buffer, 0x120, 2);
    Picture(1, 0.8);
    e.Move(3);
    Picture(2, 0.5);
    CHECK(To(p) && To(p)->particle == 2);
    // They all end between updates, and the effect is used again.
    Set(e.buffer, 0x120, 0);
    Picture(2, 0.9);
    Set(e.buffer, 0x120, 2);
    e.Move(10);
    Picture(3, 0.5);
    e.Move(20);
    Picture(4, 0.5);
    CHECK(To(p) && To(p)->particle == 15);
    Forget();
}

// Hit sparks and dust come from a pool. The next one is the same object moved
// to a new place with its clock back at the start.
static void CheckReused()
{
    static Type pooled;
    Set(pooled.at, 0x18, Name("LionNiagaraComponent"));
    Set(pooled.at, 0x40, static_cast<void*>(effectType.at));
    auto p = Component(1, pooled, 14);
    auto age = [&](int64_t time) { Set(p, 0x7C0, time); };
    Ask({ p });
    age(100);
    Picture(1, 0.5);
    age(200);
    Move(p, 10);
    Picture(2, 0.5);
    CHECK(To(p) && Close(To(p)->y, 5));
    age(50);
    Move(p, 198);
    Picture(3, 0.5);
    CHECK((!To(p) || To(p)->y == 198) && Y(p) == 198);
    age(150);
    Move(p, 208);
    Picture(4, 0.5);
    CHECK(To(p) && Close(To(p)->y, 203));
    // Held still by a hit, its clock stops and it is still the same one.
    Move(p, 218);
    Picture(5, 0.5);
    CHECK(To(p) && Close(To(p)->y, 213));
    Forget();
}

// A far move out of standing still is a jump to another place. A shot that is
// already fast, or was only just fired, really does travel that far.
static void CheckJump()
{
    static Type bar;
    Set(bar.at, 0x18, Name("WidgetComponent"));
    Set(bar.at, 0x40, static_cast<void*>(plainType.at));
    auto p = Component(0, plainType, 21), shot = Component(1, plainType, 22), health = Component(2, bar, 23);
    Ask({ p, shot, health });
    Picture(1, 0.5);
    Move(shot, 182);
    Picture(2, 0.5);
    CHECK(To(shot) && Close(To(shot)->y, 91));
    Move(shot, 431);
    Picture(3, 0.5);
    CHECK(To(shot) && Close(To(shot)->y, 306.5));
    Move(p, 150);
    Move(health, 150);
    Picture(4, 0.5);
    CHECK((!To(p) || To(p)->y == 150) && Y(p) == 150);
    CHECK(To(health) && Close(To(health)->y, 75));
    Move(p, 160);
    Picture(5, 0.5);
    CHECK(To(p) && Close(To(p)->y, 155));
    Move(p, 280);
    Picture(6, 0.5);
    CHECK(!To(p) || To(p)->y == 280);
    Move(p, 400);
    Picture(7, 0.5);
    CHECK(To(p) && Close(To(p)->y, 340));
    Forget();
}

// The camera shakes at the picture's own rate, or follows a bone that settles a
// picture late. It is still blended from one fight update to the next, with the
// health bars that hang in front of it.
static void CheckShake()
{
    static Type bar;
    Set(bar.at, 0x18, Name("WidgetComponent"));
    Set(bar.at, 0x40, static_cast<void*>(plainType.at));
    auto health = Component(0, bar, 24);
    alignas(16) static BYTE view[0x900];
    int frame = 0;
    Ask({ health });
    auto see = [&](bool step, double t, double y)
    {
        Move(health, y);
        Set(view, 8, y);
        frame += step;
        phase = { step, true, t };
        Aim(view, true);
        Picture(frame, t);
        return Read<double>(view, 8);
    };
    see(true, 0, 0);
    see(true, 0.25, 10);
    CHECK(Close(see(false, 0.75, 13), 7.5) && To(health) && Close(To(health)->y, 7.5));
    CHECK(Close(see(true, 0.25, 20), 12.5) && To(health) && Close(To(health)->y, 12.5));
    CHECK(Close(see(false, 0.5, 21), 15) && To(health) && Close(To(health)->y, 15));
    CHECK(Close(see(false, 0.75, 19), 17.5) && To(health) && Close(To(health)->y, 17.5));
    // The fight stopped, or the camera went somewhere else: the real one is used.
    CHECK(see(false, 1, 26) == 26 && Y(health) == 26);
    CHECK(Close(see(true, 0.5, 30), 28) && To(health) && Close(To(health)->y, 28));
    CHECK(see(false, 0.75, 900) == 900 && Y(health) == 900);
    CHECK(Close(see(true, 0.5, 905), 902.5));
    Forget();
}

// A flame that burns at the picture's own rate on a rocket that does not.
static void CheckFlame()
{
    auto p = Component(1, effectType, 7);
    static Effect e;
    e.Fill(p);
    Ask({ p });
    for (int i = 1; i < 40; ++i)
    {
        Move(p, i * 10);
        e.Move(float(i));
        Picture(i, 0.25);
        if (i > 3) CHECK(To(p) && Close(To(p)->y, i * 10 - 7.5) && To(p)->particle == i);
        e.Move(i + 0.5f);
        Picture(i, 0.75);
        if (i > 3) CHECK(To(p) && Close(To(p)->y, i * 10 - 2.5) && To(p)->particle == i + 0.5f);
        CHECK(Y(p) == i * 10 && Ref(e.set, 0x78) == e.buffer);
    }
    Forget();
}

// After a bad read everything goes back, and smoothing works again.
static void CheckRecovery()
{
    auto p = Component(0, plainType, 5), q = Component(2, plainType, 8);
    Ask({ p, q });
    Picture(1, 0.5);
    Move(p, 10);
    Move(q, 20);
    breakOn = q;
    Picture(2, 0.5);
    CHECK(Y(p) == 10 && Y(q) == 20 && strstr(fault, "writing 0x8"));
    breakOn = nullptr;
    Picture(3, 0.5);
    Move(p, 20);
    Move(q, 40);
    Picture(4, 0.5);
    CHECK(To(p) && Close(To(p)->y, 15) && To(q) && Close(To(q)->y, 30) && Y(p) == 20 && Y(q) == 40);
    Forget();
}

// Thousands of pictures of things moving, stopping, dying and being replaced.
// A dead effect gives its memory back, so touching it again is caught.
static void CheckCrowd()
{
    unsigned seed = 1;
    auto roll = [&](unsigned n) { seed = seed * 1664525 + 1013904223; return (seed >> 8) % n; };
    struct Thing { BYTE* p; Effect* e; double y; };
    Thing things[8]{};
    int index = 20, frame = 100, blends = 0;
    double part = 0;
    for (int picture = 0; picture < 20000; ++picture)
    {
        part += 0.1 + roll(90) / 100.0;
        const bool step = part >= 1;
        if (step) { part -= 1; ++frame; }
        pendingCount = 0;
        for (int i = 0; i < 8; ++i)
        {
            auto& t = things[i];
            if (t.p && !roll(60))
            {
                objects[3 * Read<int>(t.p, 0xC)] = nullptr;
                if (t.e) VirtualFree(t.e, 0, MEM_RELEASE);
                t = {};
            }
            if (!t.p && (step || !roll(10)))
            {
                index = index < 250 ? index + 1 : 20;
                if (objects[3 * index]) continue;
                t.p = Component(i, i & 1 ? effectType : plainType, index);
                if (i & 1)
                {
                    t.e = new (VirtualAlloc(nullptr, sizeof(Effect), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)) Effect;
                    nameEnd = 200;
                    t.e->Fill(t.p);
                }
            }
            if (!t.p) continue;
            // An effect can also finish while its component stays.
            if (t.e && !roll(200))
            {
                Set(t.p, 0x620, static_cast<void*>(nullptr));
                VirtualFree(t.e, 0, MEM_RELEASE);
                t.e = nullptr;
            }
            if (step && roll(4))
            {
                t.y = roll(20) ? t.y + roll(20) : roll(2000);
                Move(t.p, t.y);
                if (t.e)
                {
                    t.e->Move(float(roll(50)));
                    if (!roll(5)) { t.e->ids[0] += 2; t.e->ids[1] += 2; }
                    Set(t.e->buffer, 0x120, int(roll(3)));
                }
            }
            if (step || !roll(3)) pending[pendingCount++] = t.p;
        }
        Picture(frame, part);
        CHECK(!fault[0]);
        for (auto& t : things)
        {
            if (!t.p) continue;
            const auto sent = To(t.p);
            CHECK(Y(t.p) == t.y);
            if (t.e) CHECK(Ref(t.e->set, 0x78) == t.e->buffer);
            if (sent && sent->y != t.y) ++blends;
        }
    }
    CHECK(blends > 1000);
    std::printf("Crowd: %d blended places.\n", blends);
    Forget();
}

int main(int argc, char**)
{
    keepGoing = argc > 1;
    setvbuf(stdout, nullptr, _IONBF, 0);
    g_base = static_cast<BYTE*>(VirtualAlloc(nullptr, 0xC000000, MEM_RESERVE, PAGE_NOACCESS));
    CHECK(g_base);
    Set(Page(WorldRva), 0, static_cast<void*>(world));
    static void* chunks[1] = { objects };
    Set(Page(ObjectsRva, 32), 0, static_cast<void*>(chunks));
    Set(g_base + ObjectsRva, 0x14, 256);
    Set(Page(0xAFA0800, 64), 0x10, static_cast<void*>(names));
    Jump(RefreshRva, reinterpret_cast<void*>(Sent));
    Jump(FlushRva, reinterpret_cast<void*>(Flushed));
    Set(skinnedType.at, 0x18, Name("SkinnedMeshComponent"));
    Set(effectType.at, 0x18, Name("NiagaraComponent"));
    Set(plainType.at, 0x18, Name("StaticMeshComponent"));
    CheckPlaces();
    CheckEarly();
    CheckReplaced();
    CheckFollower();
    CheckTurn();
    CheckParticles();
    CheckReloaded();
    CheckLateStart();
    CheckReused();
    CheckJump();
    CheckShake();
    CheckFlame();
    CheckRecovery();
    fault[0] = 0;
    CheckCrowd();
    std::puts("Lion scene tests passed.");
}
