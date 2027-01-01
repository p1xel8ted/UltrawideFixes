#pragma once
#include <vector>

// The game's own layout code. Changing its results leaves nothing to put back afterwards.
static Target freeLayout = { "free layout", "40 55 41 54 41 55 41 56 41 57 48 8D AC 24 ? ? ? ? 48 81 EC 20 04 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 ? ? ? ? 4C 8D A1 58 02 00 00" };
static Target stackedLayout = { "stacked layout", "40 55 53 57 41 55 41 56 48 8D AC 24 ? ? ? ? 48 81 EC 90 01 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 45 ? 48 8B D9" };
static Target screenHolder = { "screen holder", "48 8D 05 ? ? ? ? 48 8B F9 48 89 01 48 8D 05 ? ? ? ? 48 89 81 40 03 00 00 E8 ? ? ? ? 48 8D 05 ? ? ? ? 48 89 87 40 03 00 00" };

static Target boxLayout = { "row and column layout", "83 B9 ? ? 00 00 00 4D 8B C8 4C 8B C2 48 8D 91 ? ? 00 00 0F B6 0D" };
static Target enemyLimits = { "enemy marker limits", "48 8B 88 ? ? 00 00 48 8D 55 B0 E8 ? ? ? ? F3 0F 10 08 F3 0F 10 40 04 EB" };

static Target pointerDistance = { "distance to the pointer", "40 53 55 56 57 48 81 EC E8 00 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 84 24 ? ? ? ? 48 8B AC 24" };
static Target damagePlace = { "damage number place", "48 89 5C 24 ? 48 89 6C 24 ? 48 89 7C 24 ? 41 56 48 81 EC ? ? 00 00 48 8B 01 49 8B E9 4D 8B F0 48 8B DA 48 8B F9 FF 90 ? ? 00 00 48 85 C0 0F 84" };

static constexpr int LayoutSlot = 72;
static void** holderTable;      // marks the widget that carries a whole screen or control

// Position and size of one widget on screen, as the game keeps it.
struct Geometry
{
    float width, height, scale;
    float left, top;            // on screen, before any animation
    float x, y;                 // inside its parent
    float matrix[4], moveX, moveY;
    BYTE flags;
    BYTE pad[3];
};
static_assert(sizeof(Geometry) == 0x38);

struct Arranged
{
    Geometry at;
    BYTE* widget;
    void* owner;
};
static_assert(sizeof(Arranged) == 72);

struct ArrangedList
{
    BYTE visibility;
    BYTE pad[7];
    BYTE inside[4 * sizeof(Arranged)];
    Arranged* data;
    int count, capacity;

    Arranged* Items() { return data ? data : reinterpret_cast<Arranged*>(inside); }
};
static_assert(offsetof(ArrangedList, data) == 0x128 && offsetof(ArrangedList, count) == 0x130);

// Where a widget is drawn, in pixels.
struct Span
{
    float left, right, top, bottom;
    bool upright;

    Span(const Geometry& at)
    {
        const float across = at.width * at.matrix[0], down = at.height * at.matrix[3];
        left = at.moveX + min(across, 0.f);
        right = at.moveX + max(across, 0.f);
        top = at.moveY + min(down, 0.f);
        bottom = at.moveY + max(down, 0.f);
        // A picture turned upside down is left with a tiny tilt from rounding.
        upright = at.matrix[0] && at.matrix[3] && fabsf(at.matrix[1]) < 1e-5f && fabsf(at.matrix[2]) < 1e-5f;
    }
};

static BYTE* ParentOf(BYTE* widget)
{
    BYTE* references = At<BYTE*>(widget, 0x48);
    return references && At<int>(references, 8) > 0 ? At<BYTE*>(widget, 0x40) : nullptr;
}

// The screen or control this widget carries, if it carries one.
static BYTE* Carried(BYTE* widget)
{
    return At<void**>(widget, 0) == holderTable ? At<BYTE*>(widget, 0x350) : nullptr;
}

// The nearest screen or control around this widget, or the outermost one.
static BYTE* HeldBy(BYTE* widget, bool outermost)
{
    BYTE* found = nullptr;
    for (int i = 0; widget && i < 128; ++i, widget = ParentOf(widget))
    {
        BYTE* user = Carried(widget);
        if (!user) continue;
        found = user;
        if (!outermost) break;
    }
    return found;
}

// Pictures and text hold no other widgets, so their layout function returns straight away.
static bool HoldsNothing(BYTE* widget)
{
    const BYTE* code = static_cast<const BYTE*>(At<void**>(widget, 0)[LayoutSlot]);
    return *code == 0xC2 || *code == 0xC3;
}

typedef float* (*DamagePlaceFn)(void*, float*, const float*, const float*);
static DamagePlaceFn placeDamage;

enum Kind { Menu, Results, Centred, Hud, Marker, Picture, Numbers, Flash };

struct Point { float x, y; };

// The interface is drawn for 3840x2160 and scaled to fit.
static float InterfaceScale()
{
    return min(screenWidth / 3840.f, screenHeight / 2160.f);
}

// Where the middle 3840x2160 of the screen starts, measured from the corner of the HUD or menu.
static Point MiddleBox(bool menu)
{
    const float scale = InterfaceScale();
    if (!(scale > 0)) return {};
    return { (screenWidth / scale - 3840) * .5f - settings.Inset(menu) / scale, (screenHeight / scale - 2160) * .5f };
}

static Kind KindOf(BYTE* type)
{
    struct Seen { BYTE* type; unsigned name; Kind kind; };
    static thread_local Seen seen[1024];
    const unsigned name = At<unsigned>(type, 0x18);
    const size_t first = (reinterpret_cast<ULONG_PTR>(type) >> 5) & 1023;
    Seen* entry = &seen[first];
    for (int i = 0; i < 8; ++i)
    {
        Seen& here = seen[(first + i) & 1023];
        if (here.type == type && here.name == name) return here.kind;
        if (here.type) continue;
        entry = &here;
        break;
    }

    // These follow points in the 3D view or the pointer, or already fit their own picture.
    static const char* const markers[] = { "AttachedEnemyPositionWidgetBase", "FieldPlayerBindWidgetBase",
        "SeaFlowGimmickTPSWidget", "RecTargetSelectLine", "WBP_Field_InteractWidgets_C", "WBP_RouteGuideDock_C",
        "WBP_RecFieldHUDDamageNum_C", "WBP_BattleHUD_HunterMarkScene_C",
        "WBP_Battle_HUD_EnemySubStatus_C", "WBP_TargetSelect_C", "WBP_EventManaMultilingualWidget_C" };
    // Recorded videos and still pictures.
    static const char* const pictures[] = { "WBP_EventManaWidget_C", "WBP_GimmickMovieWidget_C",
        "WBP_EventScreenWidget_C", "WBP_EventScreenWidget_FilmEffect_C" };
    Kind kind = Menu;
    if (Inherits(type, "WBP_RecBattleResult_NEW_C")) kind = Results;
    // The demo badge on the title screen is placed from the left edge, but the logo from the middle. The falling
    // satellite drawing is placed by a share of the width that is only right at 16:9.
    if (Inherits(type, "WBP_RecGameTitle_C") || Inherits(type, "WBP_UI_Twice_SatelliteCrash_Spine_C")) kind = Centred;
    if (Inherits(type, "RecFieldHUD") || Inherits(type, "RecBattleHUDBase")) kind = Hud;
    for (const char* text : markers) if (Inherits(type, text)) kind = Marker;
    for (const char* text : pictures) if (Inherits(type, text)) kind = Picture;
    if (Inherits(type, "WBP_Battle_HUD_DamageNum_C")) kind = placeDamage ? Numbers : Marker;
    if (Inherits(type, "WBP_Battle_HUD_BuffDebuffAnim_FlashEffect_C")) kind = Flash;
    *entry = { type, name, kind };
    return kind;
}

static void LogOnce(BYTE* user, const char* what)
{
    static thread_local std::vector<std::pair<unsigned, const char*>> logged;
    const std::pair<unsigned, const char*> key{ At<unsigned>(ClassOf(user), 0x18), what };
    for (const auto& one : logged) if (one == key) return;
    logged.push_back(key);
    int length = 0;
    const char* name = NameOf(ClassOf(user), length);
    Log("Screen \"%.*s\": %s.", name ? length : 0, name ? name : "", what);
}

// Moves the sides of a widget to these places on screen.
static void SetSides(Geometry& at, float left, float right, float scale)
{
    const Span now(at);
    at.width = (right - left) / fabsf(at.matrix[0]);
    at.x += (left - now.left) / scale;
    at.left += left - now.left;
    at.moveX = at.matrix[0] < 0 ? right : left;
}

static void SetEnds(Geometry& at, float top, float bottom, float scale)
{
    const Span now(at);
    at.height = (bottom - top) / fabsf(at.matrix[3]);
    at.y += (top - now.top) / scale;
    at.top += top - now.top;
    at.moveY = at.matrix[3] < 0 ? bottom : top;
}

static void Move(Geometry& at, float across, float down, float scale)
{
    at.x += across / scale;
    at.y += down / scale;
    at.left += across;
    at.top += down;
    at.moveX += across;
    at.moveY += down;
}

// A video or still picture that has been given the whole screen. Show it at its own shape.
static void KeepShape(Geometry& at, const Span& span, float scale)
{
    const float width = span.right - span.left, height = span.bottom - span.top;
    const float side = (width - height * wide) * .5f, end = (height - width / wide) * .5f;
    if (side > 1) SetSides(at, span.left + side, span.right - side, scale);
    else if (end > 1) SetEnds(at, span.top + end, span.bottom - end, scale);
}

// The middle of the screen that a 16:9 picture covers, and which of its edges a widget comes up to.
struct Middle
{
    const float width = float(screenWidth), height = float(screenHeight);
    const float side = max((width - height * wide) * .5f, 0.f), end = max((height - width / wide) * .5f, 0.f);

    bool Fits() const { return width < 1 || (side < 1 && end < 1); }
    bool Left(const Span& at) const { return at.left <= side + 3; }
    bool Right(const Span& at) const { return at.right >= width - side - 3; }
    bool Top(const Span& at) const { return at.top <= end + 3; }
    bool Bottom(const Span& at) const { return at.bottom >= height - end - 3; }

    // Takes the chosen edges on to the edges of the screen.
    void Stretch(Geometry& item, bool left, bool right, bool top, bool bottom, float scale) const
    {
        const Span at(item);
        left = left && at.left > 0;
        right = right && at.right < width;
        top = top && end > 1 && at.top > 0;
        bottom = bottom && end > 1 && at.bottom < height;
        if (left || right) SetSides(item, left ? 0 : at.left, right ? width : at.right, scale);
        if (top || bottom) SetEnds(item, top ? 0 : at.top, bottom ? height : at.bottom, scale);
    }
};

// The picture of a video that has just been given its place. It is drawn straight afterwards.
struct Video
{
    BYTE *picture, *user;
    bool seeThrough;
};
static thread_local Video shownVideo;

static void NoteVideo(BYTE* user, const Middle& middle, ArrangedList* list, int before)
{
    shownVideo = {};
    const BYTE* seeThrough = FieldOf(user, "Alpha");
    if (!seeThrough || list->count != before + 1) return;
    const Arranged& only = list->Items()[before];
    const Span span(only.at);
    if (!span.upright || !HoldsNothing(only.widget)) return;
    if (!middle.Left(span) || !middle.Right(span) || !middle.Top(span) || !middle.Bottom(span)) return;
    shownVideo = { only.widget, user, *seeThrough != 0 };
}

static void Place(BYTE* panel, const Geometry& at, ArrangedList* list, int before)
{
    const Middle middle;
    const float width = middle.width;
    if (list->count == before || middle.Fits() || !(at.scale > 0)) return;
    const Span whole(at);
    const bool cuts = At<BYTE>(panel, 0x3C) == 1;
    const bool across = middle.Left(whole) && middle.Right(whole);
    if (!whole.upright || (!across && !cuts)) return;

    BYTE* const nearest = HeldBy(panel, false);
    const Kind around = nearest ? KindOf(ClassOf(nearest)) : Menu;
    if (around == Picture) NoteVideo(nearest, middle, list, before);
    if (around >= Marker) return;
    // The battle results cut their title off where the 16:9 picture ends.
    if (cuts && around == Results) At<BYTE>(panel, 0x3C) = 0;
    if (!across) return;
    Arranged* const items = list->Items();
    if (!nearest)
    {
        // This one holds a screen the game has just put up.
        for (int i = before; i < list->count; ++i)
        {
            Geometry& item = items[i].at;
            const Span span(item);
            BYTE* user = Carried(items[i].widget);
            if (!user || !span.upright || span.left > 1 || span.right < width - 1) continue;
            const Kind kind = KindOf(ClassOf(user));
            if (kind == Picture)
            {
                KeepShape(item, span, at.scale);
                LogOnce(user, "video or still picture, shown whole");
            }
            else if (kind == Marker) LogOnce(user, "follows the 3D view, left at full width");
            else if (kind == Flash)
            {
                // It is given a place in the HUD, but starts from the middle of the screen.
                const Point box = MiddleBox(false);
                Move(item, -box.x * at.scale, -box.y * at.scale, at.scale);
                LogOnce(user, "flashes over a status icon, moved to match the HUD");
            }
            else
            {
                const float inset = kind == Centred ? middle.side : settings.Inset(kind != Hud);
                LogOnce(user, kind == Hud ? "part of the HUD" : kind == Centred ? "kept in the middle 16:9 of the screen"
                    : "a menu, window or full-screen effect");
                if (inset > 0) SetSides(item, inset, width - inset, at.scale);
            }
        }
        return;
    }

    // Menus cut off at their own edges would cut their backgrounds there too.
    const bool narrowed = whole.left > 1;
    const bool shortened = middle.end > 1 && whole.top > 1 && middle.Top(whole) && middle.Bottom(whole);
    if ((narrowed || shortened) && cuts) At<BYTE>(panel, 0x3C) = 0;
    for (int i = before; i < list->count; ++i)
    {
        Geometry& item = items[i].at;
        const Span span(item);
        if (!span.upright) continue;
        const bool left = middle.Left(span), right = middle.Right(span), top = middle.Top(span), bottom = middle.Bottom(span);
        if (BYTE* user = Carried(items[i].widget))
        {
            const Kind kind = KindOf(ClassOf(user));
            if (kind == Picture && left && right) KeepShape(item, span, at.scale);
            if (kind == Numbers && left && right)
            {
                LogOnce(user, "damage numbers, placed in the middle 16:9 of the screen");
                SetSides(item, middle.side, width - middle.side, at.scale);
                if (top && bottom) SetEnds(item, middle.end, middle.height - middle.end, at.scale);
            }
            if (kind != Marker || !narrowed) continue;
            LogOnce(user, "follows the 3D view, kept in place while the HUD moves in");
            if (left && right) SetSides(item, 0, width, at.scale);
            else SetSides(item, span.left - whole.left, span.right - whole.left, at.scale);
        }
        else if (HoldsNothing(items[i].widget))
        {
            // Backgrounds, dims and edge effects go on to the edges of the screen.
            if (left && right) middle.Stretch(item, true, true, top && (bottom || shortened), bottom && (top || shortened), at.scale);
            // The battle results have a picture in two of the corners.
            else if (around == Results && left != right && top != bottom)
            {
                Move(item, left ? -span.left : width - span.right, top ? -span.top : middle.height - span.bottom, at.scale);
            }
        }
    }
}

// Some backgrounds are several pictures side by side or stacked. The outer ones go on to the edges of the screen.
static void PlaceRow(BYTE* panel, const Geometry& at, ArrangedList* list, int before)
{
    const Middle middle;
    if (list->count == before || middle.Fits() || !(at.scale > 0)) return;
    const Span whole(at);
    if (!whole.upright || !(middle.Left(whole) && middle.Right(whole)) && !(middle.Top(whole) && middle.Bottom(whole))) return;
    Arranged* const items = list->Items();
    for (int i = before; i < list->count; ++i)
    {
        const Span span(items[i].at);
        // Anything lower than this is a line of text or buttons. Strips that run right across count as one picture.
        const Span& tall = middle.Left(span) && middle.Right(span) ? whole : span;
        if (!span.upright || tall.bottom - tall.top < middle.height * .25f) return;
        if (Carried(items[i].widget) || !HoldsNothing(items[i].widget)) return;
    }
    BYTE* const nearest = HeldBy(panel, false);
    if (!nearest) return;
    const Kind around = KindOf(ClassOf(nearest));
    if (around >= Marker) return;
    LogOnce(nearest, "has a background made of several pictures, taken to the edges of the screen");
    for (int i = before; i < list->count; ++i)
    {
        const Span span(items[i].at);
        middle.Stretch(items[i].at, middle.Left(span), middle.Right(span), middle.Top(span), middle.Bottom(span), at.scale);
    }
}

typedef __int64 (*ArrangeFn)(BYTE*, const Geometry*, ArrangedList*, void*);
static ArrangeFn arrangeFree, arrangeStacked;

static __int64 ArrangeFree(BYTE* panel, const Geometry* at, ArrangedList* list, void* layers)
{
    const int before = list->count;
    const __int64 result = arrangeFree(panel, at, list, layers);
    Place(panel, *at, list, before);
    return result;
}

static __int64 ArrangeStacked(BYTE* panel, const Geometry* at, ArrangedList* list, void* unused)
{
    const int before = list->count;
    const __int64 result = arrangeStacked(panel, at, list, unused);
    // Only inside the game's own screens. The engine stacks whole windows with this too.
    if (HeldBy(panel, false)) Place(panel, *at, list, before);
    return result;
}

typedef void (*ArrangeBoxFn)(BYTE*, const Geometry*, ArrangedList*);
static ArrangeBoxFn arrangeBox;

static void ArrangeBox(BYTE* panel, const Geometry* at, ArrangedList* list)
{
    const int before = list->count;
    arrangeBox(panel, at, list);
    PlaceRow(panel, *at, list, before);
}

// The game hides enemy markers that fall outside the battle HUD. They still use the whole screen when the HUD moves in.
typedef float* (*HudSizeFn)(BYTE*, float*);
static HudSizeFn hudSize;

static float* HudSize(BYTE* hud, float* size)
{
    float* const result = hudSize(hud, size);
    const float inset = settings.Inset(false), width = float(screenWidth);
    if (inset <= 0) return result;
    const float stock = result[0];
    result[0] *= width / (width - inset * 2);
    static float logged;
    if (logged != result[0]) Log("Enemy markers allowed across %.0f units instead of %.0f.", logged = result[0], stock);
    return result;
}

// Enemy details are only given for enemies inside the screen size this widget was made for.
static void WidenDetails(BYTE* scene)
{
    static Point written;
    static bool strange;
    const float scale = InterfaceScale();
    if (!(scale > 0)) return;
    Point& limit = At<Point>(scene, 0x3F8);
    const Point size = { (screenWidth - settings.Inset(false) * 2) / scale, screenHeight / scale };
    if (fabsf(limit.x - size.x) < 1 && fabsf(limit.y - size.y) < 1) return;
    if (!(limit.x == 3840 && limit.y == 2160) && !(limit.x == written.x && limit.y == written.y))
    {
        if (!strange) Log("Enemy details: the size limit is not where it was expected, left alone.");
        strange = true;
        return;
    }
    Log("Enemy details: size limit %.0fx%.0f changed to %.0fx%.0f.", limit.x, limit.y, size.x, size.y);
    limit = written = size;
}

// Battle details describe whatever the pointer is close to. The game takes the HUD to be a 16:9 picture in the middle
// of the screen, so places in a taller or wider HUD come out too high or too far left.
typedef void (*DistanceFn)(BYTE*, BYTE*, Point, Point*, float*);
static DistanceFn distanceTo;

static void DistanceTo(BYTE* asking, BYTE* widget, Point pointer, Point* middle, float* distance)
{
    BYTE* const type = ClassOf(asking);
    if (Named(type, "WBP_Battle_HUD_EnemyStatusScene_C")) WidenDetails(asking);
    const Point before = *middle;
    const float old = *distance;
    distanceTo(asking, widget, pointer, middle, distance);
    if (before.x == middle->x && before.y == middle->y && old == *distance) return;
    // Item buttons in menus ask for their place too.
    const bool menu = Named(type, "WBP_ItemBtnMini_C");
    const Point box = MiddleBox(menu);
    if (fabsf(box.x) < 1 && fabsf(box.y) < 1) return;
    middle->x += box.x;
    middle->y += box.y;
    *distance = hypotf(pointer.x - middle->x, pointer.y - middle->y);
    static Point logged[2];
    if (logged[menu].x == box.x && logged[menu].y == box.y) return;
    logged[menu] = box;
    Log("%s: places moved %.0f units across and %.0f down to match the %s.", menu ? "Item guide" : "Battle details", box.x, box.y,
        menu ? "menu" : "HUD");
}

// Damage numbers are kept inside a 3840x2160 screen, so their places are given from the middle 16:9 of this one.
static float* PlaceDamage(void* character, float* place, const float* offset, const float* spread)
{
    float* const result = placeDamage(character, place, offset, spread);
    const float scale = InterfaceScale();
    if (!(scale > 0)) return result;
    const float side = (screenWidth / scale - 3840) * .5f, end = (screenHeight / scale - 2160) * .5f;
    result[0] -= side;
    result[1] -= end;
    static Point logged;
    if (logged.x == side && logged.y == end) return result;
    logged = { side, end };
    Log("Damage numbers: places counted from %.0f units across and %.0f down.", side, end);
    return result;
}

// Moving the mouse picks the closest enemy. The game measures enemies as if the HUD were the whole screen at 3840x2160.
static Point OnWholeScreen(Point at)
{
    const float scale = InterfaceScale();
    if (!(scale > 0)) return at;
    return { (at.x * scale + settings.Inset(false)) * 3840 / screenWidth, at.y * scale * 2160 / screenHeight };
}

static ProcessEventFn sendEvent;

static void SendEvent(BYTE* object, BYTE* function, void* values)
{
    if (!values || At<WORD>(function, 0xB6) != sizeof(Point) || !Named(function, "ConfirmTargetDistance"))
    {
        sendEvent(object, function, values);
        return;
    }
    // The same values go on to the card picker afterwards, so they are put back.
    Point& pointer = *static_cast<Point*>(values);
    const Point before = pointer;
    pointer = OnWholeScreen(before);
    static int width, height;
    if (width != screenWidth || height != screenHeight)
    {
        width = screenWidth;
        height = screenHeight;
        Log("Picking enemies by mouse: pointer %.0f, %.0f in the HUD is %.0f, %.0f on a %dx%d screen.", before.x, before.y,
            pointer.x, pointer.y, width, height);
    }
    sendEvent(object, function, values);
    pointer = before;
}

static bool InstallMarkers(const char* name)
{
    BYTE* const size = AddressIn(enemyLimits, 12, 16);
    return InstallFeature(name, { Require(enemyLimits),
        { "battle HUD size", size != nullptr, size, nullptr, nullptr, (void*)&HudSize, (void**)&hudSize } });
}

static bool InstallDetails(const char* name)
{
    return InstallFeature(name, { Require("name table", FindNames()), Detour(pointerDistance, &DistanceTo, &distanceTo) });
}

static bool InstallEnemyPicking(const char* name)
{
    return InstallFeature(name, { Require("name table", FindNames()), Detour(processEvent, &SendEvent, &sendEvent) });
}

static bool InstallLayout(const char* name)
{
    BYTE* table = AddressIn(screenHolder, 3, 8 * (LayoutSlot + 1));
    if (table) holderTable = reinterpret_cast<void**>(table);
    return InstallFeature(name, { Require("name table", FindNames()), Require("screen holder", table != nullptr),
        Detour(freeLayout, &ArrangeFree, &arrangeFree), Detour(stackedLayout, &ArrangeStacked, &arrangeStacked),
        Detour(boxLayout, &ArrangeBox, &arrangeBox) });
}

static bool InstallDamage(const char* name)
{
    return InstallFeature(name, { Require("HUD and menu width", arrangeFree != nullptr), Detour(damagePlace, &PlaceDamage, &placeDamage) });
}
