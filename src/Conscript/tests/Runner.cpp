// Offline test of the production lookups. No game process or game code is loaded.
#include <cassert>
#include <cmath>
#include "../../MVCI/minhook/include/MinHook.h"
#include "../../Native/NativeFix.h"
#include "../Runner.h"
#include "../Layout.h"

alignas(16) static BYTE image[8192];

static void Point(BYTE* operand, const BYTE* destination)
{
    LONG delta = (LONG)(destination - operand - sizeof(LONG));
    memcpy(operand, &delta, sizeof(delta));
}

static void CheckRegistrations(int shift)
{
    g_base = image;
    g_text = { image + shift, 4096 };
    g_rdata = { image + shift + 4096, 256 };
    g_data = { image + shift + 4352, 256 };
    memset(image, 0, sizeof(image));
    BYTE* name = g_rdata.start;
    memcpy(name, "first\0second\0third\0other", 25);
    BYTE* code = g_text.start;
    BYTE* registerFn = code + 3904;
    for (int index = 0; index < 110; index++)
    {
        BYTE* p = code + 32 * index;
        memcpy(p, "\x48\x8D\x15", 3);
        Point(p + 3, code + 3744 + index);
        BYTE* label = p + 7;
        if (index == 0)
        {
            memcpy(label, "\x45\x33\xC0", 3);
            label += 3;
        }
        else if (index == 1)
        {
            memcpy(label, "\x41\xB8\x09\0\0\0", 6);
            label += 6;
        }
        else memcpy(p + 14, "\x45\x8D\x41\x02", 4);
        memcpy(label, "\x48\x8D\x0D", 3);
        Point(label + 3, name + (index == 0 ? 0 : index == 1 ? 6 : index == 2 ? 13 : 19));
        BYTE* call = index < 2 ? label + 7 : p + 18;
        *call = 0xE8;
        Point(call + 1, registerFn);
    }
    Builtin first{ "first" }, second{ "second" }, third{ "third" }, duplicate{ "other" }, missing{ "no" };
    Builtin* targets[] = { &first, &second, &third, &duplicate, &missing };
    FindBuiltins(targets, _countof(targets));
    assert(first.Fn() && first.at == code + 3744 && second.Fn() && third.Fn());
    assert(!duplicate.Fn() && duplicate.matches == 107 && !missing.Fn());
    Point(code + 18, registerFn + 16);
    FindBuiltins(targets, _countof(targets));
    assert(!first.Fn() && !Found(first.AsTarget()) && second.Fn() && third.Fn());

    auto pairs = (ULONG_PTR*)g_data.start;
    pairs[0] = (ULONG_PTR)name;
    pairs[1] = (ULONG_PTR)code;
    pairs[2] = (ULONG_PTR)(name + 6);
    pairs[3] = 0xFFFFFFFF;
    assert(Gml("first").at == code && !Found(Gml("missing")));
    assert(FindVariable("second") == (int*)&pairs[3]);
    memcpy(pairs + 4, pairs, 4 * sizeof(*pairs));
    assert(!Found(Gml("first")) && Gml("first").matches == 2 && !FindVariable("second"));
    assert(!g_rdata.Contains((ULONG_PTR)name + 255, 2));
}

static void CheckPaperCall(int shift)
{
    g_base = image;
    g_imageSize = sizeof(image);
    BYTE* code = image + shift;
    memset(image, 0, sizeof(image));
    BYTE* draw = code + 128;
    memcpy(draw, "\x48\x83\xEC\x70", 4);
    Target renderer{ "sprite", "48 83 EC 70" };
    CountMatches(renderer, code, code + 256);
    assert(Found(renderer));
    Target page{ "paper", "49 8B CC E8 ?? ?? ?? ??" };
    memcpy(code, "\x49\x8B\xCC\xE8", 4);
    Point(code + 4, draw);
    assert(SpriteCall(page, code, code + 64, renderer) == code + 8);
    Section calls = PageRange(page, code, code + 64, renderer);
    assert(calls.Contains((ULONG_PTR)code + 2) && calls.Contains((ULONG_PTR)code + 63));
    assert(!calls.Contains((ULONG_PTR)code + 64));
    Point(code + 4, draw + 8);
    assert(!PageRange(page, code, code + 64, renderer).size);
    Point(code + 4, draw);
    memcpy(code + 16, code, 8);
    Point(code + 20, draw);
    assert(!PageRange(page, code, code + 64, renderer).size);
    assert(!SpriteCall(page, code + 24, code + 64, renderer));
}

static void CheckGlobals()
{
    memset(g_text.start, 0, g_text.size);
    for (int index = 0; index < 120; index++)
    {
        BYTE* p = g_text.start + 32 * index;
        memcpy(p, "\x48\x8B\x0D....\x48\x8B\x01\x8B\x15....\xFF\x50\x08", 19);
        Point(p + 3, g_data.start);
        Point(p + 12, g_data.start + 16);
    }
    assert(FindGlobals() && g_globals == (void**)g_data.start);
    for (int index = 0; index < 20; index++) Point(g_text.start + 32 * index + 3, g_data.start + 8);
    assert(!FindGlobals() && !g_globals);
    // Ignore the competing object's sites if the supposed index is not in the data section.
    for (int index = 0; index < 20; index++) Point(g_text.start + 32 * index + 12, g_rdata.start);
    assert(FindGlobals() && g_globals == (void**)g_data.start);
}

static RValue field{ 10 };
static int calls;
static RValue* Get(void*, int id)
{
    calls++;
    return id == 1 ? (RValue*)((BYTE*)&field + 1) : &field;
}

static void CheckFields()
{
    void* table[] = { nullptr, (void*)Get };
    void** owner = table;
    g_rdata = { (BYTE*)table, sizeof(table) };
    g_text = { (BYTE*)Get, 1 };
    int key = -1;
    assert(!SetField(&owner, &key, 20) && !calls);
    key = 1;
    assert(!SetField(&owner, &key, 20) && calls == 1);
    key = 2;
    assert(!SetField(&owner, &key, NAN) && field.real == 10);
    field.kind = 1;
    assert(!SetField(&owner, &key, 20) && field.real == 10);
    field.kind = 0;
    assert(SetField(&owner, &key, 20) && field.real == 20);
    table[1] = nullptr;
    assert(!Field(&owner, &key));
    owner++;
    assert(!Field(&owner, &key));
}

static void CheckLayouts()
{
    const int monitors[][2] = {
        { 3440, 1440 }, { 3840, 1620 }, { 1920, 1200 }, { 1920, 1080 },
        { 2560, 1080 }, { 3441, 1440 }, { 3200, 900 }, { 3200, 600 }, { 5120, 2880 }
    };
    for (const auto& monitor : monitors)
    {
        const int w = monitor[0], h = monitor[1];
        int matches = 0;
        for (const auto& p : Presets)
        {
            Layout l = DisplayLayout(p.width, p.height, w, h, w, h, 0);
            if (l.view <= w && l.height <= h)
            {
                Layout resized = DisplayLayout(p.width, p.height, l.view, l.height, w, h, 0);
                assert(resized.view == l.view && resized.height == l.height);
            }
            if (l.view == w && l.height == h)
            {
                assert(PresetFor(h).id == p.id && l.hud == w);
                matches++;
            }
        }
        assert(matches == 1);
    }
    assert(PresetFor(1440).id == 10);
    Layout wide = DisplayLayout(2560, 1440, 3200, 600, 3440, 1440, 0);
    Placement placement = Place(wide, 3200, 600);
    assert(std::fabs(placement.left + placement.right * placement.pixels - 3200) < 0.001);
    Placement page = Place(wide, 1920, 1200, true);
    assert(page.top == 60 && page.left == 0 && page.pixels == 0.75);
    Layout tall = DisplayLayout(1920, 1080, 1920, 1200, 3440, 1440, 0);
    page = Place(tall, 3200, 600, true);
    assert(page.top == 0 && page.left == 1120 && page.pixels == 0.5);
    assert(TitleScenery(640, 480).margin == 0 && TitleScenery(640, 640).margin == 0);
    assert(TitleScenery(0, 1440).margin == 0 && TitleScenery(640, NAN).margin == 0);
    Scenery scene = TitleScenery(640, 1440);
    assert(std::round(scene.margin * 5760) == 1600 && std::round(scene.width * 5760) == 2560);
    // The 556-wide fade ends before the 640-wide room. Both have to cover the
    // full client, including when only the fade needs extending.
    int draws = 0;
    auto checkFade = [&](double centre, int direction) {
        assert(direction == -1 && std::fabs(centre - 240) == 556);
        ++draws;
    };
    RepeatSides(240, 556, 0, 480, checkFade);
    RepeatSides(240, 556, -38, 518, checkFade);
    RepeatSides(240, NAN, -480, 960, checkFade);
    assert(draws == 0);
    RepeatSides(240, 556, -60, 540, checkFade);
    RepeatSides(240, 640, -60, 540, checkFade);
    assert(draws == 2);
    RepeatSides(240, 556, -480, 960, checkFade);
    assert(draws == 4);
    for (double extra : { 0.25, 120.0, 319.5, 320.0, 320.25, 480.0, 960.0, 1700.0 })
    {
        double x = 0, source = 0;
        assert(PaperStrips(extra, [&](double from, double width, double at, int direction) {
            bool flip = direction < 0;
            assert(width > 0 && (from == 0 || from >= 160));
            assert(from + width <= 320 || from + width == 480);
            assert(std::fabs((flip ? from + width : from) - source) < 0.0001);
            assert(std::fabs((flip ? at - width : at) - x) < 0.0001);
            source = flip ? from : from + width;
            x += width;
        }));
        assert(std::fabs(x - 480 - extra) < 0.0001 && source == 480);
        x = source = 0;
        int bindings = 0;
        assert(PaperStrips(extra, [&](double from, double width, double at, int direction) {
            bool flip = direction < 0;
            assert(width > 0 && from >= 0 && from + width <= 480.0001);
            assert(std::fabs((flip ? from + width : from) - source) < 0.0001);
            assert(std::fabs((flip ? at - width : at) - x) < 0.0001);
            if (flip) assert((from >= 60 && from + width <= 188.0001) || (from >= 292 && from + width <= 420.0001));
            if (from < 240 && from + width > 240)
            {
                assert(!flip && std::fabs(at - from - extra / 2) < 0.0001);
                ++bindings;
            }
            source = flip ? from : from + width;
            x += width;
        }, { 60, 188 }, { 292, 420 }));
        assert(bindings == 1 && std::fabs(x - 480 - extra) < 0.0001 && std::fabs(source - 480) < 0.0001);
        x = 0;
        bindings = 0;
        assert(PaperStrips(extra, [&](double from, double width, double at, int direction) {
            assert(std::fabs((direction < 0 ? at - width : at) - x) < 0.0001);
            if (from < 240 && from + width > 240)
            {
                assert(direction > 0 && std::fabs(at - from - extra / 2 - 114) < 0.0001);
                ++bindings;
            }
            x += width;
        }, { 100, 124 }, { 356, 388 }, 114));
        assert(bindings == 1 && std::fabs(x - 480 - std::fmax(extra, extra / 2 + 114)) < 0.0001);
    }
    auto invalid = [](double, double, double, int) { assert(false); };
    assert(!PaperStrips(NAN, invalid));
    assert(!PaperStrips(600, invalid, { 100, 100 }));
    assert(!PaperStrips(600, invalid, { 100, 225 }, { 200, 300 }));
    assert(!PaperStrips(600, invalid, { 100, 225 }, { 280, 481 }));
    MapStrips(NAN, invalid);
    MapStrips(0, invalid);
    wide = MakeLayout(1920, 1080, 3200, 600, 0);
    const Layout normal = MakeLayout(1920, 1080, 1920, 1080, 0);
    assert(wide.menu == normal.menu && wide.view != normal.view);
    assert(!HoldPage(wide, wide, true, false, false));
    assert(HoldPage(wide, normal, true, false, false));
    assert(HoldPage(wide, tall, true, true, false));
    assert(HoldPage(wide, wide, true, true, false));
    assert(!HoldPage(wide, normal, false, true, false));
    assert(!HoldPage(wide, normal, false, false, true));
    assert(HoldPage(wide, tall, false, false, true));
    assert(!HoldPage({}, normal, true, false, true));
    for (double margin : { 0.25, 82.5, 201.5, 202.0, 202.25, 240.0, 480.0, 700.0 })
    {
        double x = 0, source = 77;
        MapStrips(margin, [&](double from, double width, double at, int direction) {
            bool flip = direction < 0;
            assert(width > 0 && from >= 77 && from + width <= 279);
            assert((flip ? from + width : from) == source);
            assert((flip ? at - width : at) == x);
            source = flip ? from : from + width;
            x += width;
        });
        assert(x == margin);
    }
    draws = 0;
    RepeatSides(0, 640, -1160, 1160, [&](double centre, int direction) {
        assert((std::fabs(centre) == 640 && direction == -1) || (std::fabs(centre) == 1280 && direction == 1));
        ++draws;
    });
    assert(draws == 4);
    Layout l = DisplayLayout(2560, 1600, 3200, 600, 3840, 1620, 1);
    assert(l.view == 8640 && l.menu == 2880 && l.hud == l.menu && l.height == 1620);
    assert(!DisplayLayout(2560, 1440, 1920, 1080, 3440, 1440, 0).changed);
    assert(NextAspect(0, Wide) == 0 && NextAspect(1, 21.0 / 9) == 0);
    assert(NextAspect(2, 32.0 / 9) == 0 && NextAspect(2, 48.0 / 9) == 3);
}

int main()
{
    CheckRegistrations(0);
    CheckRegistrations(512);
    CheckGlobals();
    CheckFields();
    CheckPaperCall(0);
    CheckPaperCall(512);
    CheckLayouts();
    puts("PASS: Conscript registrations, relocation, redirection, duplicates, globals, fields, native presets, HUD widths, title repeats, paper joins, bindings and map margins.");
}
