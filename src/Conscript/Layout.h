#pragma once
#include <cmath>
#include <initializer_list>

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

// Offset slots must keep their coordinates across the entire resize, even
// when the window returns to its original size before the page closes.
static bool HoldPage(const Layout& current, const Layout& next, bool offsetSlots, bool fitting, bool cachedControls)
{
    if (current.height <= 0) return false;
    if (offsetSlots && (fitting || !(current == next))) return true;
    return cachedControls && (current.height != next.height || current.menu != next.menu);
}

// Where the menu pages sit in the window: pixels per unit, and the empty units each side.
struct Placement
{
    double pixels = 1, left = 0, top = 0, side = 0, right = 0;
};

static Placement Place(const Layout& l, double clientWidth, double clientHeight, bool fitPage = false)
{
    Placement p;
    p.pixels = clientHeight / l.height;
    if (fitPage && l.menu * p.pixels > clientWidth)
    {
        p.pixels = clientWidth / l.menu;
        p.top = std::floor((clientHeight - l.height * p.pixels) / 2);
    }
    p.left = std::floor((clientWidth - l.menu * p.pixels) / 2);
    p.side = p.left / p.pixels;
    p.right = (clientWidth - p.left) / p.pixels;
    return p;
}

// The title room is centred in the camera.
struct Scenery
{
    double margin = 0, width = 0;
};

static Scenery TitleScenery(double room, double camera)
{
    if (!(room >= 1 && room < camera) || !std::isfinite(camera)) return {};
    return { (camera - room) / (2 * camera), room / camera };
}

// Each copy meets its neighbour at the same edge of the artwork.
template <class Draw>
static void RepeatSides(double centre, double width, double left, double right, Draw draw)
{
    if (!(width >= 1 && left < centre && centre < right) ||
        !std::isfinite(right - left) || !std::isfinite(width)) return;
    for (int side : { -1, 1 })
    {
        double gap = (side < 0 ? centre - left : right - centre) - width / 2;
        for (int i = 0; i * width < gap; ++i)
            draw(centre + side * (i + 1) * width, i % 2 ? 1 : -1);
    }
}

// Only repeat plain material. With two samples, leave the binding between
// them in the middle. Coordinates are in the original 480-pixel sheet.
struct Sample { int left, right; };

template <class Draw>
static bool PaperStrips(double extra, Draw draw, Sample first = { 160, 320 }, Sample second = {}, double shift = 0)
{
    if (!(extra > 0 && extra <= 65536 && shift >= 0 && shift <= 480) ||
        first.left < 0 || first.left >= first.right || first.right > 480 ||
        (second.right && (first.right > second.left || second.left >= second.right || second.right > 480))) return false;
    // A storage box pushes the central plate to the right. Keep the
    // original right edge off screen if it already reaches past the client.
    double add = second.right ? extra / 2 + shift : extra;
    double from = 0, offset = 0;
    for (Sample area : { first, second })
    {
        if (!area.right || add <= 0) break;
        int pairs = (int)std::ceil(add / (2 * (area.right - area.left)));
        double strip = add / (2 * pairs);
        double start = (area.left + area.right - strip) / 2, end = start + strip;
        draw(from, end - from, offset + from, 1);
        for (int i = 1; i < 2 * pairs; ++i)
        {
            bool mirror = (i & 1) != 0;
            draw(start, strip, offset + end + (mirror ? i : i - 1) * strip, mirror ? -1 : 1);
        }
        from = start;
        offset += add;
        add = extra - offset;
    }
    draw(from, 480 - from, offset + from, 1);
    return true;
}

// The grid is vignetted at both ends. Cut between grid lines and fold
// the middle five cells outwards, starting at the edge of the map.
template <class Draw>
static void MapStrips(double margin, Draw draw)
{
    if (!(margin > 0 && margin <= 65536)) return;
    constexpr int start = 77, end = 279, width = end - start;
    for (int i = 0; i * width < margin; ++i)
    {
        double at = i * width;
        double count = std::fmin(width, margin - at);
        bool flip = (i & 1) != 0;
        draw(flip ? end - count : start, count, flip ? at + count : at, flip ? -1 : 1);
    }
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

// The menu saves one of fifteen IDs. Use its highest fitting row for native
// resolution, including displays whose height falls between two presets.
static Layout DisplayLayout(double width, double height, double clientWidth, double clientHeight,
    double screenWidth, double screenHeight, int hud)
{
    const Preset& native = PresetFor(screenHeight);
    const double originalWidth = width, originalHeight = height;
    if (width == native.width && height == native.height && screenHeight >= Presets[0].height &&
        screenWidth >= Tall * screenHeight)
    {
        height = screenHeight;
        if (screenWidth <= Wide * screenHeight && clientWidth * screenHeight == screenWidth * clientHeight)
        {
            width = screenWidth;
        }
        else
        {
            width = EvenWidth(height, Wide);
        }
    }
    // On a 16:10 monitor keep a distinct height for each menu entry.
    if (screenWidth == Tall * screenHeight && clientWidth == Tall * clientHeight)
    {
        // The 768p row needs an integer 8:5 size for the game's exact aspect test.
        height = 5 * std::round(height / 5);
        width = height * Tall;
    }
    Layout l = MakeLayout(width, height, clientWidth, clientHeight, hud);
    if (width != originalWidth || height != originalHeight) l.changed = true;
    if (height == screenHeight && clientWidth == screenWidth && clientHeight == screenHeight &&
        screenWidth >= Tall * screenHeight && l.view != screenWidth)
    {
        if (l.hud == l.view) l.hud = screenWidth;
        l.view = screenWidth;
    }
    return l;
}
