#include "Projection.h"
#include "Hud.h"
#include "Movement.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

using namespace Lion;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #expr); std::exit(1); } } while (0)

static Projection Stock(int width, int height, Rect box)
{
    Projection data{};
    data.full = { 0, 0, width, height };
    data.constrained = box;
    data.perspective[0][0] = 1.0 / std::tan(65.0 * std::acos(-1.0) / 360.0);
    data.ortho[0][0] = 2.0 / 1200;
    data.perspective[2][3] = data.ortho[3][3] = 1;
    for (auto matrix : { data.perspective, data.ortho })
    {
        matrix[1][1] = matrix[0][0] * Aspect;
        matrix[2][0] = 0.125;
        matrix[2][1] = -0.25;
        matrix[3][0] = -0.375;
        matrix[3][1] = 0.5;
        matrix[3][2] = 10;
    }
    return data;
}

static void CheckUnchanged(Projection data)
{
    const auto before = data;
    CHECK(!Expand(data));
    CHECK(std::memcmp(&before, &data, sizeof(data)) == 0);
}

static void CheckExpansion(int width, int height, Rect box, double orthoAspect = Aspect)
{
    auto data = Stock(width, height, box);
    data.ortho[1][1] = data.ortho[0][0] * orthoAspect;
    const auto before = data;
    CHECK(Expand(data));
    CHECK(!data.constrained.left && !data.constrained.top);
    CHECK(data.constrained.right == width && data.constrained.bottom == height);
    const double ratio = double(width) / height;
    for (bool perspective : { true, false })
    {
        const auto old = perspective ? before.perspective : before.ortho;
        const auto now = perspective ? data.perspective : data.ortho;
        const double original = perspective ? Aspect : orthoAspect;
        const double sx = ratio > Aspect ? original / ratio : 1;
        const double sy = ratio < Aspect ? ratio / original : 1;
        CHECK(std::abs(now[0][0] * width - now[1][1] * height) < 1e-9);
        for (int row = 0; row < 4; ++row)
        {
            CHECK(std::abs(now[row][0] - old[row][0] * sx) < 1e-12);
            CHECK(std::abs(now[row][1] - old[row][1] * sy) < 1e-12);
            CHECK(now[row][2] == old[row][2] && now[row][3] == old[row][3]);
        }
    }
    CheckUnchanged(data);
}

static void CheckPause()
{
    const Backdrop wide{{3, 1}, 2}, tall{{1, 10.0 / 9}, 2};
    CHECK(!Same(wide, Backdrop{wide.scale, 0}));
    for (int reject : {0, 1, 2, 3})
    {
        Backdrop blur = wide, bg{};
        int calls = 0;
        const auto result = SetBackdrops(blur, bg, tall, [&](bool first, Backdrop value) {
            auto& layer = first ? blur : bg;
            ++calls;
            layer.scale = value.scale;
            if ((calls == 1 && reject == 1) || (calls == 2 && reject >= 2) ||
                (calls == 3 && reject == 3)) return false;
            layer.clip = value.clip;
            return true;
        });
        if (!reject)
        {
            CHECK(result == Result::Applied && Same(blur, tall) && Same(bg, tall));
        }
        else
        {
            CHECK(calls == (reject == 1 ? 2 : 4));
            CHECK(result == (reject == 3 ? Result::Incomplete : Result::Restored));
            CHECK(Same(blur, wide));
            if (reject != 3) CHECK(Same(bg, {}));
        }
    }
}

static void CheckSelectionArt()
{
    ArtScale initial{};
    const auto portrait = initial.fit(1, 1200, false);
    CHECK(portrait.original == 1 && portrait.applied == 0.9f);
    CHECK(portrait.fit(portrait.applied, 1200, false).applied == portrait.applied);
    const auto animated = portrait.fit(1.06f, 1200, false);
    CHECK(animated.original == 1.06f && animated.applied == 1.06f * 0.9f);
    CHECK(animated.fit(animated.applied, 1080, false).applied == 1.06f);
    CHECK(animated.fit(1, 1080, false).applied == 1);
    for (float value : { 2.5f, 2.0f, 0.4f })
    {
        auto stage = initial.fit(value, 1200, true);
        CHECK(std::abs(stage.applied * 1198 - value * 1078) < 0.001f);
        for (int height : { 1200, 1201, 1440, 1920, 1200, 1080 })
        {
            stage = stage.fit(stage.applied, height, true);
            CHECK(stage.original == value);
            CHECK(std::abs(stage.applied * (height - 2) - value * 1078) < 0.001f);
        }
        CHECK(stage.applied == value);
    }
    CHECK(!initial.fit(0, 1200, true).applied);
    CHECK(!initial.fit(-1, 1200, true).applied);
    CHECK(!initial.fit(std::numeric_limits<float>::quiet_NaN(), 1200, false).applied);
    CHECK(!initial.fit(std::numeric_limits<float>::infinity(), 1200, false).applied);
    CHECK(!initial.fit(1, 2, true).applied);
    CHECK(!initial.fit(1, 1921, true).applied);
}

static void CheckHud()
{
    CHECK(Same(ControlPadding(1080), {}));
    CHECK(Same(ControlPadding(1200), { 0, 60, 0, 60 }));
    CHECK(Same(ControlPadding(1201), { 0, 60.5f, 0, 60.5f }));
    Scale scale;
    for (const NativeDisplay::Rect client : {
        NativeDisplay::Rect{0, 0, 3200, 600}, {0, 0, 3200, 900}, {0, 0, 3440, 1440},
        {0, 0, 1920, 1080}, {0, 0, 1920, 1200}, {0, 0, 1919, 1200}, {0, 0, 1920, 1080}})
    {
        const auto controls = client.fit(Aspect);
        CHECK(BackdropScale(client, scale));
        CHECK(std::abs(controls.width * scale.x - client.width) < 1e-9);
        CHECK(std::abs(controls.height * scale.y - client.height) < 1e-9);
        CHECK(scale.x == 1 || scale.y == 1);
        const int selection = SelectionHeight(client);
        const auto pad = ControlPadding(selection);
        CHECK(selection - pad.top - pad.bottom == 1080 && pad.top == pad.bottom);
    }
    CHECK(Same(scale, {}));
    CHECK(!BackdropScale({}, scale));
    CHECK(!BackdropScale({0, 0, 800, 1200}, scale));
    CHECK(!BackdropScale({0, 0, 1920, 0}, scale));
    CHECK(Same(scale, {}));
    CHECK(SelectionHeight({192, 108, 1920, 1200}) == 1200);
    CHECK(SelectionHeight({0, 0, 2560, 1600}) == 1200);
    CHECK(SelectionHeight({0, 0, 1920, 1201}) == 1201);
    CHECK(SelectionHeight({0, 0, 3200, 600}) == 1080);
    CHECK(SelectionHeight({0, 0, 1920, 1080}) == 1080);
    CHECK(SelectionHeight({0, 0, 1440, 1080}) == 1440);
    CHECK(!SelectionHeight({0, 0, 0, 1200}));
    CHECK(!SelectionHeight({0, 0, 319, 200}));
    CHECK(!SelectionHeight({0, 0, 320, 179}));
    CHECK(SelectionHeight({0, 0, 800, 1200}) == 1080);
    // An odd client width must still cover the last row. Restore the stock
    // target by rounding to the nearest pixel when the window widens.
    const int extended = SelectionHeight({0, 0, 1919, 1200});
    CHECK(extended == 1201);
    CHECK(DrawHeight(2133, extended) == 1335);
    CHECK(DrawHeight(2134, 1080) == 1200);
    CHECK(DrawHeight(2133, 1200) == 1334);
    CHECK(DrawHeight(2133, 1080) == 1200);
    CHECK(DrawHeight(1920, 1200) == 1200);
    CHECK(DrawHeight(2844, 1200) == 1778);
    Anchors current{};
    auto resize = [&](double width, double height, double x, double y)
    {
        const auto previous = current;
        CHECK(MeterAnchors({ 0, 0, width, height }, current));
        CHECK(std::abs(current.left - x) < 1e-12 && std::abs(current.right - (1 - x)) < 1e-12);
        CHECK(std::abs(current.top - y) < 1e-12 && std::abs(current.bottom - (1 - y)) < 1e-12);
        CHECK(!Same(current, previous));
        CHECK(CanAdjust(previous, previous));
        CHECK(CanAdjust(Anchors{}, previous));
    };
    resize(3200, 600, 1.0 / 3, 0);
    const auto wide = current;
    resize(3200, 900, 0.25, 0);
    CHECK(!CanAdjust(wide, current));
    resize(3440, 1440, 440.0 / 3440, 0);
    resize(1920, 1200, 0, 0.05);
    const auto tall = current;
    CHECK(MeterAnchors({ -320, 75, 1920, 1200 }, current));
    CHECK(Same(current, tall));
    resize(1920, 1080, 0, 0);
    CHECK(Same(current, Anchors{}));
    resize(3200, 600, 1.0 / 3, 0);
    CHECK(Same(current, wide));

    // A game or another mod may have changed a single edge since the last resize.
    for (auto edge : { &Anchors::left, &Anchors::top, &Anchors::right, &Anchors::bottom })
    {
        auto foreign = wide;
        foreign.*edge = std::nextafter(foreign.*edge, 0.5);
        CHECK(!Same(foreign, wide) && !CanAdjust(foreign, wide));
    }
    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK(!CanAdjust({ nan, 0, 1, 1 }, wide));
    CHECK(!MeterAnchors({}, current));
    CHECK(!MeterAnchors({ 0, 0, 3200, 0 }, current));
    CHECK(!MeterAnchors({ 0, 0, -1, 600 }, current));
    CHECK(!MeterAnchors({ 0, 0, nan, 600 }, current));
    CHECK(!MeterAnchors({ 0, 0, 3200, std::numeric_limits<double>::infinity() }, current));
    CHECK(Same(current, wide));
}

static void CheckMovement()
{
    constexpr auto stock = 1000 * Unit, frame = 1200 * Unit, arena = 2500 * Unit;
    CHECK(MovementLimit(stock, frame, arena, 1920, 1080) == stock);
    CHECK(MovementLimit(stock, frame, arena, 1920, 1200) == stock);
    CHECK(MovementLimit(stock, frame, arena, 0, 0) == stock);
    CHECK(MovementLimit(stock, 0, arena, 3440, 1440) == stock);
    CHECK(MovementLimit(stock, frame, stock - Unit, 3440, 1440) == stock);
    CHECK(MovementLimit(stock, frame, 0, 3440, 1440) == stock);
    CHECK(MovementLimit(stock, -frame, arena, 3440, 1440) == stock);
    CHECK(MovementLimit(stock, frame, arena, 3440, 1440) == stock + frame * 11 / 32);
    CHECK(MovementLimit(stock, frame, arena, 3200, 900) == stock + frame);
    CHECK(MovementLimit(stock, frame, arena, 3200, 600) == arena);
    CHECK(MovementLimit(stock, frame, arena, 32768, 180) == arena);
    CHECK(MovementLimit(stock, frame, arena, 32769, 180) == stock);
    MovementBounds state;
    state = state.next(stock, frame, arena, 3440, 1440);
    const auto first = state.applied;
    CHECK(first > stock);
    for (int i = 0; i < 90; ++i)
    {
        state = state.next(state.applied, frame, arena, 3440, 1440);
        CHECK(state.stock == stock && state.applied == first);
    }
    state = state.next(first, frame, arena, 3200, 600);
    CHECK(state.applied == arena && state.stock == stock);
    state = state.next(arena, frame, arena, 1920, 1080);
    CHECK(state.applied == stock);
    state = state.next(stock, frame, arena, 3440, 1440);
    CHECK(state.next(first, frame, arena, 0, 0).applied == stock);
    CHECK(state.next(1100 * Unit, frame, arena, 0, 0).applied == 1100 * Unit);
    // Match values from Training. The game can write a different spacing
    // during a tag and reset it again before the next resize.
    auto training = [](MovementBounds before, int64_t gap, int width = 3440) {
        return before.next(gap, 704 * Unit, 1750 * Unit, width, 1440);
    };
    state = training({}, 585 * Unit);
    CHECK(state.applied == 827 * Unit);
    state = training(state, 625 * Unit);
    CHECK(state.applied == 867 * Unit && state.stock == 625 * Unit);
    state = training(state, 750 * Unit);
    CHECK(state.applied == 750 * Unit && state.stock == state.applied);
    state = training(state, 585 * Unit);
    CHECK(state.applied == 827 * Unit);
    CHECK(training(state, state.applied, 0).applied == 585 * Unit);
    CHECK(training(state, state.applied, 2560).applied == 585 * Unit);
    CHECK(state.next(state.applied, 0, 0, 3440, 1440).applied == 585 * Unit);
    // Preserve both edge clearances while the arena is wider than the viewport.
    for (int width = 1920; width <= 5760; ++width)
    {
        const auto gap = MovementLimit(stock, frame, arena, width, 1080);
        CHECK(gap >= stock && gap <= arena);
        if (gap < arena) CHECK(frame * width / 1920 - gap == frame - stock);
    }
}

int main()
{
    CheckUnchanged(Stock(1920, 1080, { 0, 0, 1920, 1080 }));
    CheckUnchanged(Stock(3200, 600, { 0, 0, 3200, 600 }));
    CheckUnchanged(Stock(0, 0, {}));
    CheckUnchanged(Stock(3200, 900, { 0, 0, 1600, 900 }));
    CheckUnchanged(Stock(3200, 900, { 1000, 0, 2200, 900 }));
    CheckUnchanged(Stock(3200, 900, { 960, 90, 2240, 810 }));
    CheckUnchanged(Stock(1920, 1200, { 0, 62, 1920, 1142 }));
    CheckUnchanged(Stock(1920, 1200, { -1, 60, 1920, 1140 }));
    CheckUnchanged(Stock(3200, 900, { 2400, 0, 800, 900 }));
    auto bad = Stock(3200, 900, { 800, 0, 2400, 900 });
    bad.perspective[0][0] = std::numeric_limits<double>::quiet_NaN();
    CheckUnchanged(bad);
    bad = Stock(3200, 900, { 800, 0, 2400, 900 });
    bad.ortho[1][1] = 0;
    CheckUnchanged(bad);

    CheckExpansion(3200, 600, { 1066, 0, 2133, 600 });
    CheckExpansion(3200, 900, { 800, 0, 2400, 900 });
    CheckExpansion(3440, 1440, { 440, 0, 3000, 1440 });
    CheckExpansion(1920, 1200, { 0, 60, 1920, 1140 });
    CheckExpansion(1920, 1201, { 0, 61, 1920, 1141 });
    // Rounding just one projection must not distort fighters as the two blend.
    CheckExpansion(3200, 600, { 1067, 0, 2133, 600 }, 1066.0 / 600);
    CheckExpansion(1921, 1200, { 0, 60, 1921, 1140 }, 1921.0 / 1080);
    CheckHud();
    CheckSelectionArt();
    CheckPause();
    CheckMovement();
    std::puts("Lion projection, HUD and movement tests passed.");
}
