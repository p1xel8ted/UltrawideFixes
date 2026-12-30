#pragma once
#include <cmath>

// The game draws for 480x270 or 480x300 and scales that up. The chosen resolution gives the
// height, the window gives the shape.
static constexpr double Wide = 16.0 / 9, Tall = 16.0 / 10;

struct Layout
{
    bool changed = false;       // false leaves the game's own size alone
    double height = 0;
    double view = 0;            // width of the game world
    double menu = 0;            // width of the menu pages, whose artwork is always 16:9
    double hud = 0;             // width the HUD is laid out for
    double scale = 0;           // size of one art pixel in the interface

    bool operator==(const Layout& o) const
    {
        return changed == o.changed && height == o.height && view == o.view && menu == o.menu && hud == o.hud && scale == o.scale;
    }
};

struct AspectOption { const char* text; int across; };
static constexpr AspectOption Aspects[] = { { "Auto", 0 }, { "16:9", 16 }, { "21:9", 21 }, { "32:9", 32 } };
static constexpr int AspectCount = sizeof(Aspects) / sizeof(Aspects[0]);

static double EvenWidth(double height, double aspect) { return 2 * std::round(height * aspect / 2); }

// An aspect as wide as the window or wider looks the same as Auto.
static bool Narrower(int choice, double window) { return Aspects[choice].across && Aspects[choice].across / 9.0 < window - 0.005; }

static int NextAspect(int choice, double window)
{
    for (int i = choice + 1; i < AspectCount; i++)
    {
        if (Narrower(i, window)) return i;
    }
    return 0;
}

static Layout MakeLayout(double presetWidth, double presetHeight, double clientWidth, double clientHeight, int hudChoice)
{
    Layout l;
    l.height = presetHeight;
    l.view = l.menu = l.hud = presetWidth;
    l.scale = presetWidth / 480;
    if (!(presetWidth > 0 && presetHeight > 0 && clientWidth > 0 && clientHeight > 0)) return l;

    double window = clientWidth / clientHeight;
    if (window < Tall - 0.01) return l;
    if (std::fabs(window - presetWidth / presetHeight) < 0.003) return l;

    l.changed = true;
    if (window < Wide - 0.003)
    {
        // Same width, more above and below. The game has its own 16:10 layouts and tests for exactly 1.6.
        if (std::fabs(window - Tall) < 0.01)
        {
            l.height = 5 * std::round(presetWidth / Tall / 5);
            l.view = l.height * Tall;
        }
        else
        {
            l.height = std::round(presetWidth / window);
            l.view = presetWidth;
        }
        l.menu = l.hud = l.view;
        l.scale = l.view / 480;
        return l;
    }

    l.view = EvenWidth(presetHeight, window);
    l.scale = presetHeight / 270;
    l.menu = std::fmin(l.view, EvenWidth(presetHeight, Wide));
    l.hud = Narrower(hudChoice, window) ? EvenWidth(presetHeight, Aspects[hudChoice].across / 9.0) : l.view;
    return l;
}

// Where the menu pages sit in the window: pixels per unit, and the empty units each side.
struct Placement
{
    double pixels = 1, left = 0, side = 0;
};

static Placement Place(const Layout& l, double clientWidth, double clientHeight)
{
    Placement p;
    p.pixels = clientHeight / l.height;
    p.left = std::floor((clientWidth - l.menu * p.pixels) / 2);
    p.side = p.left / p.pixels;
    return p;
}

// The game's resolutions by the number it saves.
struct Preset { int id, width, height; };
static constexpr Preset Presets[] = { { 0, 480, 270 }, { 1, 480, 300 }, { 13, 960, 540 }, { 14, 960, 600 }, { 2, 1280, 720 },
    { 4, 1366, 768 }, { 3, 1280, 800 }, { 5, 1440, 810 }, { 6, 1440, 900 }, { 7, 1920, 1080 }, { 8, 1920, 1200 },
    { 10, 2560, 1440 }, { 11, 2560, 1600 }, { 9, 3840, 2160 }, { 12, 3840, 2400 } };

// The tallest resolution that is no taller than the screen.
static const Preset& PresetFor(double screenHeight)
{
    const Preset* best = &Presets[0];
    for (const Preset& p : Presets)
    {
        if (p.height <= screenHeight) best = &p;
    }
    return *best;
}
