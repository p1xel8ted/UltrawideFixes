#pragma once

static Target canvas = { "free layout", "40 55 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC 10 04 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 4C 8D A1 C0 02 00 00" };
static Target overlay = { "stacked layout", "40 55 53 57 41 54 41 55 48 8D AC 24 ? ? ? ? 48 81 EC 90 01 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 48 8B D9 48 89 4D ? 48 81 C1 C0 02 00 00" };
static Target rows = { "rows and columns", "83 B9 E8 02 00 00 00 4D 8B C8 4C 8B C2 48 8D 91 C0 02 00 00 0F B6 0D ? ? ? ? 0F 84" };
static Target sized = { "sized boxes", "40 55 53 56 57 41 54 41 56 48 8D AC 24 ? ? ? ? 48 81 EC A8 01 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 00 48 8B B9 E0 02 00 00 45 33 F6" };
static Target wrapped = { "wrapping rows", "48 81 EC C8 00 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 ? ? ? ? 48 8D 44 24 20 48 89 54 24 28 48 89 44 24 38" };
static Target scaled = { "scaled pictures", "40 55 53 57 41 55 41 56 41 57 48 8D 6C 24 ? 48 81 EC 58 01 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 48 8B 99 E0 02 00 00" };
static Target holder = { "screen holder", "C6 86 B0 03 00 00 00 48 8D 8E A8 03 00 00 48 89 86 A8 03 00 00 E8 ? ? ? ? 48 8B 5C 24 30 48 8D 05 ? ? ? ? 48 89 06 48 8D 05 ? ? ? ? 48 89 86 A8 03 00 00 48 8B 74 24 38" };

typedef void (*ArrangeFn)(BYTE*, const Geometry*, ArrangedList*, bool);
static ArrangeFn arrangeCanvas, arrangeOverlay, arrangeRows, arrangeScaled;

// True for widgets that only line up other widgets. Pictures, blurs and dims are never this.
static bool OnlyLinesUp(BYTE* widget)
{
    for (int i = 0; widget && i < 8 && At<void**>(widget, 0) == screenVtable; ++i)
    {
        widget = At<BYTE*>(widget, 0x2E0);
    }
    if (!widget) return false;
    const void* arrange = At<void**>(widget, 0)[ArrangeSlot];
    return arrange == rows.at || arrange == sized.at || (Found(wrapped) && arrange == wrapped.at);
}

// Pictures and text hold no other widgets, so their arrange function returns straight away.
static bool HoldsNothing(BYTE* widget)
{
    const BYTE* arrange = static_cast<const BYTE*>(At<void**>(widget, 0)[ArrangeSlot]);
    return *arrange == 0xC2 || *arrange == 0xC3;
}

static void Shift(Arranged& item, float x, const Geometry& parent)
{
    item.at.x += x;
    item.at.left += x * parent.scale;
    item.at.moveX += x * parent.matrix[0];
    item.at.moveY += x * parent.matrix[1];
}

static void Narrow(Arranged& item, float x, const Geometry& parent)
{
    if (item.at.width <= 2 * x) return;
    item.at.width -= 2 * x;
    Shift(item, x, parent);
}

static BYTE* SlotOf(BYTE* panel, BYTE* widget)
{
    BYTE** slots = At<BYTE**>(panel, 0x2D0);
    const int count = At<int>(panel, 0x2D8);
    for (int i = 0; slots && i < count; ++i)
    {
        if (slots[i] && At<BYTE*>(slots[i], 0x10) == widget) return slots[i];
    }
    return nullptr;
}

// Space to leave at each side of this panel, in its own units. Only for panels as wide as the screen.
static float InsetFor(BYTE* panel, const Geometry& at)
{
    if (!settings.Inset(false) && !settings.Inset(true)) return 0;
    if (!(at.scale > 0) || fabsf(at.width * at.scale - screenWidth) > 2) return 0;
    const Kind kind = ScreenOf(panel);
    return kind == Hud || kind == Menu ? settings.Inset(kind == Menu) / at.scale : 0;
}

// Shading that reached the edge of the screen has to go on reaching it once its menu has moved inwards.
static void ReachEdges(BYTE* panel, const Geometry& at, ArrangedList* list, int before, bool row = false)
{
    const float inset[] = { settings.Inset(false), settings.Inset(true) };
    if (!(at.scale > 0) || (!inset[0] && !inset[1])) return;
    const float width = float(screenWidth), height = float(screenHeight);
    Kind kind = Other;
    Arranged* const items = list->Items();
    float beside = 0;           // where the picture before this one was, before any change
    for (int i = before; i < list->count; ++i)
    {
        Arranged& item = items[i];
        // In a row, a picture with another beside it stops where that one starts.
        const bool first = !row || i == before || beside >= item.at.x;
        const bool last = !row || i + 1 == list->count || items[i + 1].at.x <= item.at.x;
        beside = item.at.x;
        // Some of these pictures are mirrored, and those are drawn leftwards from their right side.
        const float across = item.at.matrix[0], size = item.at.width * fabsf(across);
        const float left = item.at.moveX - (across < 0 ? size : 0), right = left + size;
        const float tall = item.at.height * fabsf(item.at.matrix[3]);
        if (!across || item.at.matrix[1] || item.at.matrix[2] || tall < 1 || (left < 1 && right > width - 1) ||
            !HoldsNothing(item.widget)) continue;
        for (int menu = 0; menu < 2; ++menu)
        {
            const float from = inset[menu], to = width - from;
            if (!from) continue;
            const bool atLeft = first && left > 1 && left <= from + 3 && right > from + 3;
            const bool atRight = last && right < width - 1 && right >= to - 3 && left < to - 3;
            // Either as tall as the screen, or a strip across the whole menu, which can be made of two halves.
            const bool half = row && size > (to - from) * .4f;
            if (!(atLeft && atRight) && (!(atLeft || atRight) || (tall < height * .85f && !half))) continue;
            if (kind == Other) kind = ScreenOf(panel);
            if (kind != (menu ? Menu : Hud)) continue;
            const float newLeft = atLeft ? 0 : left, newRight = atRight ? width : right;
            item.at.width = (newRight - newLeft) / fabsf(across);
            item.at.x += (newLeft - left) / at.scale;
            item.at.left += newLeft - left;
            item.at.moveX = across < 0 ? newRight : newLeft;
            break;
        }
    }
}

// The title videos have the logo in them until the menu buttons appear.
static bool ShowsLogo(BYTE* menu)
{
    return Named(ClassOf(menu), "WBP_MainMenuScreen_C") && !At<bool>(menu, 0x620);
}

// The story videos and the title logo are recorded pictures. Show all of them, with bars if needed.
static bool RecordedPicture(BYTE* box)
{
    BYTE* widget = box;
    BYTE* player = HeldBy(widget);
    if (Named(ClassOf(player), "WBP_FullScreenMoviePlayer_C")) return true;
    if (!Named(ClassOf(player), "WBP_MoviePlayer_C")) return false;
    // The story player holds this one, and it is the inner box that crops the picture.
    player = HeldBy(widget);
    return Named(ClassOf(player), "WBP_FullScreenMoviePlayer_C") || ShowsLogo(player);
}

// Behind the title video is a still of the logo stretched over the screen. Keep it from showing beside the video.
static void HideStillLogo(BYTE* panel, Arranged* items, int count)
{
    if (count < 2 || At<void**>(items[1].widget, 0) != screenVtable || !HoldsNothing(items[0].widget) ||
        !Named(ClassOf(At<BYTE*>(items[1].widget, 0x3B8)), "WBP_MoviePlayer_C")) return;
    BYTE* widget = panel;
    if (ShowsLogo(HeldBy(widget))) items[0].at.width = 0;
}

static void ArrangeOverlay(BYTE* panel, const Geometry* at, ArrangedList* list, bool)
{
    const int before = list->count;
    reinterpret_cast<void(*)(BYTE*, const Geometry*, ArrangedList*)>(arrangeOverlay)(panel, at, list);
    if (list->count == before) return;
    HideStillLogo(panel, list->Items() + before, list->count - before);
    const float inset = InsetFor(panel, *at);
    if (!inset) return ReachEdges(panel, *at, list, before);
    for (int i = before; i < list->count; ++i)
    {
        Arranged& item = list->Items()[i];
        BYTE* slot = SlotOf(panel, item.widget);
        if (!slot) continue;
        if (At<void**>(item.widget, 0) == screenVtable)
        {
            BYTE* user = At<BYTE*>(item.widget, 0x3B8);
            if (user && KindOf(ClassOf(user)) == Fixed) continue;
        }
        const BYTE side = slot[0x24];       // 0 full width, 1 left, 2 centre, 3 right
        // A picture as tall as the panel is shading for the edge of the screen.
        if (side && slot[0x25] == 0 && HoldsNothing(item.widget)) continue;
        // Something as wide as the screen has its contents moved instead.
        const bool whole = fabsf(item.at.width - at->width) < 1;
        if (side == 1 && !whole) Shift(item, inset, *at);
        else if (side == 3 && !whole) Shift(item, -inset, *at);
        else if (side != 2 && OnlyLinesUp(item.widget)) Narrow(item, inset, *at);
    }
}

static void ArrangeCanvas(BYTE* panel, const Geometry* at, ArrangedList* list, bool layers)
{
    const int before = list->count;
    arrangeCanvas(panel, at, list, layers);
    if (list->count == before) return;
    const float inset = InsetFor(panel, *at);
    if (!inset) return ReachEdges(panel, *at, list, before);
    for (int i = before; i < list->count; ++i)
    {
        Arranged& item = list->Items()[i];
        BYTE* slot = SlotOf(panel, item.widget);
        if (!slot) continue;
        const float from = At<float>(slot, 0x48), to = At<float>(slot, 0x50);
        if (from == to)
        {
            if (fabsf(item.at.width - at->width) >= 1) Shift(item, inset * (1 - 2 * from), *at);
        }
        else if (from <= 0 && to >= 1 && OnlyLinesUp(item.widget)) Narrow(item, inset, *at);
    }
}

static void ArrangeRows(BYTE* panel, const Geometry* at, ArrangedList* list, bool)
{
    const int before = list->count;
    reinterpret_cast<void(*)(BYTE*, const Geometry*, ArrangedList*)>(arrangeRows)(panel, at, list);
    ReachEdges(panel, *at, list, before, true);
}

static void ArrangeScaled(BYTE* box, const Geometry* at, ArrangedList* list, bool)
{
    auto original = reinterpret_cast<void(*)(BYTE*, const Geometry*, ArrangedList*)>(arrangeScaled);
    int& fit = At<int>(box, 0x3C0);             // 2 whole, 3 full width, 5 covers the screen
    BYTE& worked = At<BYTE>(box, 0x470);        // a scale worked out earlier in the frame
    const int before = fit;
    const bool whole = (before == 3 || before == 5) && At<int>(box, 0x3D0) == 0 && RecordedPicture(box);
    // A video can sit in two of these boxes, one inside the other.
    struct Seen { BYTE* box; int width, height; };
    static thread_local Seen seen[2];
    Seen& last = seen[before == 5];
    if (whole && (last.box != box || last.width != screenWidth || last.height != screenHeight))
    {
        last = { box, screenWidth, screenHeight };
        Log("Recorded video on a %dx%d screen: whole picture shown (the game asked for fit %d).", last.width, last.height, before);
    }
    if (!whole) return original(box, at, list);
    const BYTE had = worked;
    fit = 2;
    worked = 0;
    original(box, at, list);
    fit = before;
    worked = had;
}
