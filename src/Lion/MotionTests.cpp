#include "../Native/NativeLog.h"
#include <cstdlib>
#include <limits>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #expr); std::exit(1); } } while (0)

static ULONGLONG testTime = 1000;
#define GetTickCount64() testTime
#include "MotionSettings.h"
#include "ParticleBlend.h"
#undef GetTickCount64

using namespace Lion;

static bool Near(double a, double b) { return std::abs(a - b) < 1e-6; }

static void CheckClock()
{
    Clock clock;
    // The first update has nothing before it.
    CHECK(!clock.Next(10, 10.5).blend);
    auto p = clock.Next(11, 11.0);
    CHECK(p.step && p.blend && Near(p.t, 0));
    p = clock.Next(11, 11.4);
    CHECK(!p.step && p.blend && Near(p.t, 0.4));
    p = clock.Next(11, 11.8);
    CHECK(!p.step && Near(p.t, 0.8));
    p = clock.Next(12, 12.2);
    CHECK(p.step && Near(p.t, 0.2));

    // A slow picture can cover two or three updates.
    p = clock.Next(14, 14.0);
    CHECK(p.step && p.blend && Near(p.t, 0.5));
    // Longer than that is a pause or a load. A lower number is a rewind.
    CHECK(!clock.Next(30, 30.5).blend);
    CHECK(clock.Next(31, 31.5).blend);
    CHECK(!clock.Next(5, 5.5).blend);

    // Even pictures at 144 Hz move the same distance each time.
    Clock even;
    even.Next(0, 0.5);
    double last = -1;
    for (int i = 0; i < 1000; ++i)
    {
        const double target = 1 + i * 60.0 / 144;
        const auto now = even.Next(int(target), target);
        CHECK(now.blend);
        const double shown = even.from + (even.to - even.from) * now.t;
        CHECK(i == 0 || Near(shown - last, 60.0 / 144));
        CHECK(Near(target - shown, 1));
        last = shown;
    }
    // While paused the target stops on a whole update and the picture holds.
    Clock paused;
    paused.Next(4, 4.5);
    paused.Next(5, 5.0);
    for (int i = 0; i < 5; ++i) CHECK(Near(paused.Next(5, 5.0).t, 0));
    CHECK(!paused.Next(5, std::numeric_limits<double>::quiet_NaN()).blend);
}

static void CheckBlend()
{
    const double half = std::sqrt(0.5);
    const Transform a{ { 0, 0, 0, 1 }, { 0, 10, 0 }, 0, { 1, 1, 1 }, 0 };
    Transform b{ { 0, 0, half, half }, { 4, 20, 8 }, 0, { 2, 1, 1 }, 0 };
    auto m = Mix(a, b, 0.5);
    CHECK(Near(m.position.x, 2) && Near(m.position.y, 15) && Near(m.position.z, 4) && Near(m.scale.x, 1.5));
    CHECK(Near(m.rotation.z, std::sin(std::atan(1.0) / 2)) && Near(Dot(m.rotation, m.rotation), 1));
    // The same turn written with the other sign must not spin the long way.
    b.rotation = { 0, 0, -half, -half };
    m = Mix(a, b, 0.5);
    CHECK(Near(std::abs(m.rotation.z), std::sin(std::atan(1.0) / 2)));
    CHECK(Near(AngleMix(350, 10, 0.5), 360) && Near(AngleMix(-170, 170, 0.5), -180));

    CHECK(!Cut(a, b, 300) && Cut(a, b, 5));
    b.scale.y = -1;
    CHECK(Cut(a, b, 300));
    b.scale.y = 1;
    // Facing the other way is a change of side. A fast swing is not.
    b.rotation = { 0, 0, 1, 0 };
    CHECK(Turned(a.rotation, b.rotation) && Mix(a, b, 0.5).rotation.z == 1 && Near(Mix(a, b, 0.5).position.x, 2));
    b.rotation = { 0, 0, -0.5, -std::sqrt(0.75) };
    CHECK(!Turned(a.rotation, b.rotation));
    b.position.x = std::numeric_limits<double>::quiet_NaN();
    CHECK(Cut(a, b, 300));
}

static Particles::Layout Columns()
{
    Particles::Layout l;
    auto add = [&](const char* name, int at, int count, int number = 0) { Particles::Classify(l, name, strlen(name), at, count, number); };
    add("Age", 0, 1);
    add("Position", 1, 3);
    add("SpriteRotation", 4, 1);
    add("Velocity", 5, 3);
    add("UniqueID", 8, 0, 2);
    l.floats = 8;
    return l;
}

static void CheckParticles()
{
    using Particles::Kind;
    const auto l = Columns();
    CHECK(l.age == 0 && l.place == 1 && l.unique == 2 && l.fields.size() == 2);
    CHECK(l.fields[1].kind == Kind::Degrees);
    Particles::Layout other;
    for (auto name : { "Previous.Position", "Initial.Position", "Color", "DynamicMaterialParameter", "SubImageIndex" })
        Particles::Classify(other, name, strlen(name), 0, 3, 0);
    CHECK(other.fields.empty() && other.place < 0);

    // Particle 7 dies, 8 and 9 move, 10 is new and 9 restarted with a lower age.
    Particles::History h;
    h.idsFrom = { 7, 8, 9 };
    h.idsTo = { 8, 9, 10 };
    h.from.assign(3 * 8, 0.f);
    h.to.assign(3 * 8, 0.f);
    auto set = [](std::vector<float>& v, int i, float age, float x, float turn) { v[i] = age; v[3 + i] = x; v[12 + i] = turn; };
    set(h.from, 0, 1.0f, 5, 0);
    set(h.from, 1, 1.0f, 10, 350);
    set(h.from, 2, 1.0f, 40, 0);
    set(h.to, 0, 1.1f, 20, 10);
    set(h.to, 1, 0.1f, 50, 0);
    set(h.to, 2, 0.0f, 90, 0);
    h.Pair(l);
    CHECK(h.moves && h.match[0] == 1 && h.match[1] < 0 && h.match[2] < 0);
    std::vector<float> out(4 * 8, -1.f);
    h.Blend(l, 0.5, reinterpret_cast<BYTE*>(out.data()), 16);
    CHECK(out[4] == 15 && out[16] == 360);
    // Unmatched particles and other columns keep what the game wrote.
    CHECK(out[5] == -1 && out[6] == -1 && out[0] == -1 && out[20] == -1);

    // A particle that crossed the stage was moved there.
    h.to[3] = 1000;
    h.Pair(l);
    CHECK(!h.moves);
    h.idsFrom.clear();
    h.from.clear();
    h.Pair(l);
    CHECK(!h.moves);

    // Copies stay out of use until the renderer lets go of them.
    auto first = Particles::Spare();
    first->lent = true;
    auto second = Particles::Spare();
    CHECK(first != second);
    second->lent = true;
    *reinterpret_cast<LONG*>(first->raw + 8) = 1;
    Particles::Settle();
    CHECK(Particles::Spare() == second && Particles::Spare() == second);
    *reinterpret_cast<LONG*>(first->raw + 8) = 0;
    CHECK(Particles::Spare() == first);

    // The game may reuse its own arrays while the renderer reads the copy.
    alignas(16) BYTE buffer[Particles::BufferSize]{};
    std::vector<BYTE> arrays[3] = { std::vector<BYTE>(96, 1), std::vector<BYTE>(32, 2), std::vector<BYTE>(80, 3) };
    for (int i = 0; i < 3; ++i)
    {
        *reinterpret_cast<BYTE**>(buffer + Particles::Arrays[i]) = arrays[i].data();
        *reinterpret_cast<int*>(buffer + Particles::Arrays[i] + 8) = int(arrays[i].size());
    }
    *reinterpret_cast<LONG*>(buffer + 8) = 5;
    CHECK(Particles::Take(*first, buffer));
    for (auto& array : arrays) std::fill(array.begin(), array.end(), BYTE(9));
    for (int i = 0; i < 3; ++i)
    {
        auto own = *reinterpret_cast<BYTE**>(first->raw + Particles::Arrays[i]);
        CHECK(uintptr_t(own) % 64 == 0 && own[0] == i + 1 && own[arrays[i].size() - 1] == i + 1);
    }
    CHECK(*reinterpret_cast<LONG*>(first->raw + 8) == 0);
    *reinterpret_cast<int*>(buffer + Particles::Arrays[1] + 8) = -1;
    CHECK(!Particles::Take(*first, buffer));
}

static void CheckSettings(const wchar_t* shipped)
{
    using namespace MotionSettings;
    CHECK(Choose(L"0", L"Unlimited", L"0") == Off);
    CHECK(Choose(L"1", L"Unlimited", L"0") == 0);
    CHECK(Choose(L"1", L"unlimited", L"1") == VSync);
    CHECK(Choose(L"1", L"144", L"0") == 144 && Choose(L"1", L"500", L"1") == 500 + VSync);
    for (auto rate : { L"60", L"501", L"0", L"-1", L"", L"120.5", L"144 ", L"1200", L"fast" }) CHECK(Choose(L"1", rate, L"0") == Off);
    CHECK(Choose(L"2", L"144", L"0") == Off && Choose(L"1", L"144", L"2") == Off);

    auto* path = MovementSettings::path;
    wchar_t temp[MAX_PATH]{};
    CHECK(GetTempPathW(_countof(temp), temp) && GetTempFileNameW(temp, L"2KM", 0, path) && CopyFileW(shipped, path, FALSE));
    auto edit = [&](const wchar_t* key, const wchar_t* text) {
        CHECK(WritePrivateProfileStringW(L"Experimental", key, text, path));
        testTime += 500;
        Poll();
    };
    testTime += 500;
    Poll();
    CHECK(request == Off);
    CHECK(GetPrivateProfileIntW(L"Experimental", L"VisualInterpolation", -1, path) == 0);
    edit(L"VisualInterpolation", L"1");
    CHECK(request == 0);
    edit(L"BattleFPS", L"144");
    CHECK(request == 144);
    edit(L"BattleVSync", L"1");
    CHECK(request == 144 + VSync);
    edit(L"BattleFPS", L"30");
    CHECK(request == Off);
    edit(L"BattleFPS", L"Unlimited");
    CHECK(request == VSync);
    edit(L"VisualInterpolation", L"0");
    CHECK(request == Off);
    DeleteFileW(path);
}

int wmain(int argc, wchar_t** argv)
{
    CHECK(argc == 2);
    CheckClock();
    CheckBlend();
    CheckParticles();
    CheckSettings(argv[1]);
    std::puts("Lion motion tests passed.");
}
